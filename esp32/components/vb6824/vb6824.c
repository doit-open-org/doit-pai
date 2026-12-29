#include "vb6824.h"

#include <string.h>

#include "FreeRTOSConfig.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/projdefs.h"
#include "portmacro.h"
#include "vb_ota.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"

#include "esp_heap_caps.h"
#include "freertos/idf_additions.h"
#include "freertos/ringbuf.h"
#include <esp_timer.h>

static const char *TAG = "vb6824";

#define UART_NUM                    CONFIG_VB6824_UART_PORT

#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS)
#define AUDIO_RECV_CHENK_LEN     40
#define AUDIO_SEND_CHENK_LEN     40
#define AUDIO_SEND_CHENK_MS      20
#define SEND_BUF_LENGTH          AUDIO_SEND_CHENK_LEN*40
#define RECV_BUF_LENGTH          AUDIO_RECV_CHENK_LEN*10
#elif defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K)
#define AUDIO_RECV_CHENK_LEN     40
#define AUDIO_SEND_CHENK_LEN     320
#define AUDIO_SEND_CHENK_MS      10
#define SEND_BUF_LENGTH          AUDIO_SEND_CHENK_LEN*100
#define RECV_BUF_LENGTH          AUDIO_RECV_CHENK_LEN*10
#else
#define AUDIO_RECV_CHENK_LEN     512
#define AUDIO_SEND_CHENK_LEN     320
#define AUDIO_SEND_CHENK_MS      10
#define SEND_BUF_LENGTH          AUDIO_SEND_CHENK_LEN*100
#define RECV_BUF_LENGTH          1920*3
#endif

#define UART_QUEUE_SIZE         16
#define UART_RX_BUFFER_SIZE     AUDIO_SEND_CHENK_LEN*20
#define UART_TX_BUFFER_SIZE     AUDIO_SEND_CHENK_LEN*10

#define FRAME_MIN_LIN     (7)
#define FRAME_MAX_LIN     (512+7)
#define FRAME_PARSE_BUF_LEN (FRAME_MAX_LIN * 2)
#define VOLUME_MAX_LEVEL  (31)
#define VOLUME_RAMP_DELAY_MS (4)

typedef struct{
    uint16_t head;
    uint16_t len;
    uint16_t cmd;
}__attribute__ ((packed))frame_head_t;

typedef struct{
    uint8_t sum;
}__attribute__ ((packed))frame_last_t;

#define SWAP_16(x)          ((((x) & 0xFF) << 8) | (((x) >> 8) & 0xFF))
#define SUM8(bytes, size)   (__sum_bytes((uint8_t*)bytes, (uint16_t)size)%256)

#define FRAME_HEAD          (SWAP_16(0x55AA))
#define FRAME_DATA_LEN(h)   (SWAP_16(h->len))
#define FRAME_CHECK(h, l)   (SUM8(h, sizeof(frame_head_t) + SWAP_16(h->len)) == l->sum)

typedef struct{
    uint16_t head;
    uint16_t len;
    uint16_t cmd;
    uint8_t data[0];
}__attribute__ ((packed))vb6824_frame_t;

typedef enum
{
    VB6824_CMD_RECV_PCM = 0x2080,
    VB6824_CMD_RECV_CTL = 0x0180,
    VB6824_CMD_RECV_WAKEUP_WORD = 0x0280,
    VB6824_CMD_RECV_OTA = 0x0105,
    VB6824_CMD_SEND_PCM = 0x2081,
    VB6824_CMD_SEND_PCM_EOF = 0x0201,
    VB6824_CMD_SEND_CTL = 0x0202,
    VB6824_CMD_SEND_VOLUM = 0x0203,
    VB6824_CMD_SEND_OTA = 0x0205,
    VB6824_CMD_SEND_GET_WAKEUP_WORD = 0x0207,
    VB6824_CMD_SEND_DEEP_SLEEP = 0x0208,
}vb6824_cmd_t;
typedef enum
{
    VB6824_MODE_AUDIO = 0,
    VB6824_MODE_OTA   = 1,
}vb6824_mode_t;

static QueueHandle_t g_uart_queue = NULL;
static RingbufHandle_t g_rx_ringbuffer = NULL;
static RingbufHandle_t g_tx_ringbuffer = NULL;
static vb6824_mode_t s_mode = VB6824_MODE_AUDIO;

static SemaphoreHandle_t g_rx_mux = NULL;
static SemaphoreHandle_t g_tx_mux = NULL;

static uint8_t g_has_sleep = 0;
static uint8_t g_volume_level = VOLUME_MAX_LEVEL;
static bool g_volume_level_inited = false;

#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
#include "vb_ota.h"
static jl_ota_event_t s_ota_evt = NULL;
static esp_timer_handle_t start_ota_timer = NULL;
#endif

static esp_timer_handle_t check_wakeword = NULL;

static uint8_t s_wait_fresh_wakeup_word = 1;
static uint8_t s_wait_vb_hello = 1;
static char s_wakeup_word[32] = {"你好小智"};

static void *g_voice_command_cb_arg = NULL;
static void *g_voice_event_cb_arg = NULL;
static vb_voice_command_cb_t g_voice_command_cb = NULL;
static vb_voice_event_cb_t g_voice_event_cb = NULL;

static bool g_input_enabled = false;
static bool g_output_enabled = false;
static uint8_t *g_parse_buffer = NULL;
static uint16_t g_parse_len = 0;
static TickType_t g_last_tx_drop_log_tick = 0;

void __vb6824_frame_cb(uint8_t *frame, uint16_t frame_len);

static inline int __sum_bytes(const uint8_t* bytes, uint16_t size) {
    int sum = 0;
    for (int i = 0; i < size; i++) {
        sum += bytes[i];
    }
    return sum;
}

static inline uint8_t __volume_percent_to_hw_level(uint8_t volume_percent) {
    if (volume_percent > 100) {
        volume_percent = 100;
    }
    return (uint8_t)(((uint16_t)volume_percent * VOLUME_MAX_LEVEL) / 100);
}

static RingbufHandle_t __create_ringbuffer(size_t size, RingbufferType_t type, const char *name) {
    RingbufHandle_t ringbuf = NULL;
#if CONFIG_SPIRAM
    ringbuf = xRingbufferCreateWithCaps(size, type, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (ringbuf != NULL) {
        ESP_LOGI(TAG, "%s ringbuffer(%u) in PSRAM", name, (unsigned)size);
    }
#endif
    if (ringbuf == NULL) {
        ringbuf = xRingbufferCreate(size, type);
        if (ringbuf != NULL) {
            ESP_LOGW(TAG, "%s ringbuffer(%u) fallback to internal RAM", name, (unsigned)size);
        }
    }
    return ringbuf;
}

static uint8_t *__tx_ringbuffer_receive(TickType_t timeout_ticks, size_t *item_size) {
#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS)
    return (uint8_t *)xRingbufferReceive(g_tx_ringbuffer, item_size, timeout_ticks);
#else
    return (uint8_t *)xRingbufferReceiveUpTo(g_tx_ringbuffer, item_size, timeout_ticks, AUDIO_SEND_CHENK_LEN);
#endif
}

static uint8_t *__rx_ringbuffer_receive(TickType_t timeout_ticks, size_t *item_size, uint16_t max_size) {
#if (defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS) || defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K))
    (void)max_size;
    return (uint8_t *)xRingbufferReceive(g_rx_ringbuffer, item_size, timeout_ticks);
#else
    return (uint8_t *)xRingbufferReceiveUpTo(g_rx_ringbuffer, item_size, timeout_ticks, max_size);
#endif
}

static void __drain_tx_ringbuffer(void) {
    while (1) {
        size_t item_size = 0;
        uint8_t *item = __tx_ringbuffer_receive(0, &item_size);
        if (item == NULL) {
            break;
        }
        vRingbufferReturnItem(g_tx_ringbuffer, (void *)item);
    }
}

static void __drain_rx_ringbuffer(void) {
    while (1) {
        size_t item_size = 0;
        uint8_t *item = __rx_ringbuffer_receive(0, &item_size, RECV_BUF_LENGTH);
        if (item == NULL) {
            break;
        }
        vRingbufferReturnItem(g_rx_ringbuffer, (void *)item);
    }
}

static void __create_task_with_psram_stack(TaskFunction_t task_func, const char *name, uint32_t stack_size, void *arg, UBaseType_t priority) {
#if CONFIG_SPIRAM && CONFIG_FREERTOS_SUPPORT_STATIC_ALLOCATION
    if (xTaskCreateWithCaps(task_func, name, stack_size, arg, priority, NULL, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS) {
        return;
    }
    ESP_LOGW(TAG, "Create task %s with PSRAM stack failed, fallback to internal RAM", name);
#endif
    xTaskCreate(task_func, name, stack_size, arg, priority, NULL);
}

static bool __ensure_parse_buffer(void) {
    if (g_parse_buffer != NULL) {
        return true;
    }
#if CONFIG_SPIRAM
    g_parse_buffer = heap_caps_malloc(FRAME_PARSE_BUF_LEN, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
    if (g_parse_buffer == NULL) {
        g_parse_buffer = heap_caps_malloc(FRAME_PARSE_BUF_LEN, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    }
    if (g_parse_buffer == NULL) {
        ESP_LOGE(TAG, "malloc parse buffer failed");
        return false;
    }
    g_parse_len = 0;
    return true;
}

static void __parse_frame_buffer(void) {
    size_t offset = 0;
    while (g_parse_len >= FRAME_MIN_LIN && offset + FRAME_MIN_LIN <= g_parse_len) {
        // Find frame head first to avoid walking invalid payload byte-by-byte.
        size_t head_offset = offset;
        while (head_offset + 1 < g_parse_len) {
            uint16_t head = (uint16_t)g_parse_buffer[head_offset] | ((uint16_t)g_parse_buffer[head_offset + 1] << 8);
            if (head == FRAME_HEAD) {
                break;
            }
            ++head_offset;
        }

        if (head_offset + 1 >= g_parse_len) {
            offset = g_parse_len;
            break;
        }

        if (g_parse_len - head_offset < FRAME_MIN_LIN) {
            offset = head_offset;
            break;
        }

        frame_head_t *head = (frame_head_t *)&g_parse_buffer[head_offset];
        uint16_t payload_len = FRAME_DATA_LEN(head);
        uint16_t frame_len = sizeof(frame_head_t) + payload_len + sizeof(frame_last_t);

        if (frame_len > FRAME_MAX_LIN) {
            offset = head_offset + 1;
            continue;
        }
        if (g_parse_len - head_offset < frame_len) {
            offset = head_offset;
            break;
        }

        frame_last_t *last = (frame_last_t *)&g_parse_buffer[head_offset + sizeof(frame_head_t) + payload_len];
        if (FRAME_CHECK(head, last)) {
            __vb6824_frame_cb(&g_parse_buffer[head_offset], frame_len);
            offset = head_offset + frame_len;
        } else {
            offset = head_offset + 1;
        }
    }

    if (offset > 0 && offset < g_parse_len) {
        memmove(g_parse_buffer, g_parse_buffer + offset, g_parse_len - offset);
        g_parse_len -= offset;
    } else if (offset >= g_parse_len) {
        g_parse_len = 0;
    }
}

void __frame_parse_data(uint8_t *data, uint16_t len){
    if (data == NULL || len == 0) {
        return;
    }

#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
    if (s_mode == VB6824_MODE_OTA)
    {
        jl_ondata(data, len);
    }
#endif

    if (!__ensure_parse_buffer()) {
        return;
    }

    if ((size_t)len > FRAME_PARSE_BUF_LEN) {
        data += len - FRAME_PARSE_BUF_LEN;
        len = FRAME_PARSE_BUF_LEN;
    }
    if ((size_t)g_parse_len + len > FRAME_PARSE_BUF_LEN) {
        size_t drop = (size_t)g_parse_len + len - FRAME_PARSE_BUF_LEN;
        if (drop >= g_parse_len) {
            g_parse_len = 0;
        } else {
            memmove(g_parse_buffer, g_parse_buffer + drop, g_parse_len - drop);
            g_parse_len -= drop;
        }
    }

    memcpy(g_parse_buffer + g_parse_len, data, len);
    g_parse_len += len;
    __parse_frame_buffer();
}

void __frame_send(vb6824_cmd_t cmd, uint8_t *data, uint16_t len){
    bool tx_locked = false;
    if (g_tx_mux != NULL) {
        if (xSemaphoreTake(g_tx_mux, portMAX_DELAY) != pdTRUE) {
            return;
        }
        tx_locked = true;
    }

    uint8_t packet[FRAME_MAX_LIN] = {0};
    uint16_t idx = 0;
    uint16_t chunk_len = len;

    while (idx < len || len == 0)
    {
        if (len != 0) {
            uint16_t left = len - idx;
            chunk_len = left > AUDIO_SEND_CHENK_LEN ? AUDIO_SEND_CHENK_LEN : left;
        } else {
            chunk_len = 0;
        }
        memset(packet, 0, sizeof(packet));
        vb6824_frame_t *frame = (vb6824_frame_t *)packet;
        frame->head = FRAME_HEAD;
        frame->len = SWAP_16(chunk_len);
        frame->cmd = SWAP_16(cmd);

        if (len != 0) {
            memcpy(frame->data, data + idx, chunk_len);
            idx += chunk_len;
        }

        uint16_t packet_len = sizeof(frame_head_t) + chunk_len + sizeof(frame_last_t);
        uint8_t checksum = 0;
        for (size_t i = 0; i < packet_len - 1; i++) {
            checksum += packet[i];
        }
        packet[packet_len - 1] = checksum;
        if (g_has_sleep == 1) {
            break;
        }
        uart_write_bytes(UART_NUM, packet, packet_len);
        if (cmd == VB6824_CMD_SEND_DEEP_SLEEP) {
            g_has_sleep = 1;
        }
        if (len == 0) {
            break;
        }
    }

    if (tx_locked) {
        xSemaphoreGive(g_tx_mux);
    }
}

static void __send_pcm_frame(uint8_t *data, size_t len) {
    if (data == NULL || len == 0) {
        return;
    }
    __frame_send(VB6824_CMD_SEND_PCM, data, (uint16_t)len);
}

void __uart_task(void *arg) {
    uart_event_t event;
    uint8_t temp_buf[FRAME_MAX_LIN] = {0};  // 中间缓冲

    while (true) {
        // 等待队列事件
        if (xQueueReceive(g_uart_queue, &event, pdMS_TO_TICKS(10))) {
            switch (event.type) {
                case UART_DATA:{
                        // 尝试多次读取，直到本次事件里可读字节消耗完为止
                        int len = uart_read_bytes(UART_NUM, temp_buf, FRAME_MAX_LIN, 0);
                        if (len > 0) {
                            __frame_parse_data(temp_buf, len);
                        }
                    }
                    break;
                case UART_FIFO_OVF:
                    ESP_LOGW(TAG, "HW FIFO overflow, flushing UART.");
                    uart_flush_input(UART_NUM);
                    xQueueReset(g_uart_queue);
                    break;
                case UART_BUFFER_FULL:
                    ESP_LOGW(TAG, "Ring buffer full, flushing UART.");
                    uart_flush_input(UART_NUM);
                    xQueueReset(g_uart_queue);
                    break;
                default:
                    // ESP_LOGI(TAG, "UART event: %d", event.type);
                    break;
            }
        }
    }
}

void __uart_init(gpio_num_t tx, gpio_num_t rx){
    const uart_config_t uart_config = {
        .baud_rate = 2000000,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        // .source_clk = UART_SCLK_DEFAULT,
    };

    int intr_alloc_flags = 0;
#if CONFIG_UART_ISR_IN_IRAM
    intr_alloc_flags = ESP_INTR_FLAG_IRAM;
#endif
    uart_driver_install(UART_NUM, UART_RX_BUFFER_SIZE, UART_TX_BUFFER_SIZE, UART_QUEUE_SIZE, &g_uart_queue, intr_alloc_flags);
    uart_param_config(UART_NUM, &uart_config);
    uart_set_pin(UART_NUM, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    __create_task_with_psram_stack(__uart_task, "__uart_task", CONFIG_VB6824_UART_TASK_STACK_SIZE, NULL, 9);
}

#ifdef CONFIG_VB6824_SEND_USE_TASK
void __send_task(void *arg) {
    TickType_t last_time = xTaskGetTickCount();
    while (1)
    {
        if(g_output_enabled){
            size_t item_size = 0;
            uint8_t *item = __tx_ringbuffer_receive(portMAX_DELAY, &item_size);
            if (item != NULL) {
                if(g_output_enabled == false){
                    vRingbufferReturnItem(g_tx_ringbuffer, (void *)item);
                    goto clear_rbuffer;
                }
                TickType_t now_time = xTaskGetTickCount();
                if((now_time - last_time) >= pdMS_TO_TICKS(AUDIO_SEND_CHENK_MS)){
                    last_time = xTaskGetTickCount();
                }
                if (s_mode == VB6824_MODE_AUDIO)
                {
                    __send_pcm_frame((uint8_t *)item, item_size);
                }
                vRingbufferReturnItem(g_tx_ringbuffer, (void *)item);
                vTaskDelayUntil(&last_time, pdMS_TO_TICKS(AUDIO_SEND_CHENK_MS));
clear_rbuffer:
                if(g_output_enabled == false){
                    __drain_tx_ringbuffer();
                    continue;
                }
            }
        }else{
            vTaskDelay(10);
        }
    }
}
#else
void __send_timer_cb(void* arg){
    size_t item_size = 0;
    uint8_t *item = __tx_ringbuffer_receive(0, &item_size);
    if (item != NULL) {
        __send_pcm_frame((uint8_t *)item, item_size);
        vRingbufferReturnItem(g_tx_ringbuffer, (void *)item);
    }
}
#endif

#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
static void vb_ota_evt_cb(jl_ota_evt_id evt, uint32_t data){
    switch (evt)
    {
    case JL_OTA_START:
        s_wait_fresh_wakeup_word = 1;
        s_mode = VB6824_MODE_OTA;
        break;
    case JL_OTA_STOP:
        s_mode = VB6824_MODE_AUDIO;    
        break;
    case JL_OTA_PROCESS:
        break;
    case JL_OTA_FAIL:
        s_mode = VB6824_MODE_AUDIO;    
    case JL_OTA_SUCCESS:
        s_mode = VB6824_MODE_AUDIO; 
        do
        {
            __frame_send(VB6824_CMD_SEND_GET_WAKEUP_WORD, (uint8_t *)&s_mode, 1);
            // ESP_LOGW(TAG, "WAIT FRESH");
            vTaskDelay(100/portTICK_PERIOD_MS);
        } while (s_wait_fresh_wakeup_word);
        data = (uint32_t)s_wakeup_word;
        break;
    default:
        break;
    }
    if (s_ota_evt)
    {
        s_ota_evt(evt, data);
    }
    
    vTaskDelay(100/portTICK_PERIOD_MS);
    if (evt == JL_OTA_SUCCESS)
    {    
        jl_ws_stop();
        esp_restart();
    }
    
}
#endif

void __vb6824_frame_cb(uint8_t *data, uint16_t len){
    vb6824_frame_t *frame = (vb6824_frame_t *)data;
    frame->len = SWAP_16(frame->len);
    frame->cmd = SWAP_16(frame->cmd);
    frame->data[frame->len] = 0;

    switch (frame->cmd)
    {
    case VB6824_CMD_RECV_PCM:{
        if(s_wait_vb_hello){
            s_wait_vb_hello = 0;
        }
        if(g_input_enabled){
            xSemaphoreTake(g_rx_mux, portMAX_DELAY);
            while(xRingbufferGetCurFreeSize(g_rx_ringbuffer) < frame->len){
                size_t item_size = 0;
                uint8_t *item = __rx_ringbuffer_receive(0, &item_size, frame->len);
                if (item != NULL) {
                    vRingbufferReturnItem(g_rx_ringbuffer, (void *)item);
                }else{
                    break;
                }
            }
            xSemaphoreGive(g_rx_mux);
            if (xRingbufferSend(g_rx_ringbuffer, (void *)frame->data, frame->len, 0) != pdTRUE) {
                ESP_LOGW(TAG, "rx ringbuffer full, drop frame len:%u", frame->len);
            }
        }
        break;
    } 
    case VB6824_CMD_RECV_CTL:{
        ESP_LOGI(TAG, "vb6824 recv cmd: %04x, len: %d :%.*s", frame->cmd, frame->len, frame->len, frame->data);
#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
        if (strcmp((char *)frame->data, "升级模式") == 0)
        {
            if (g_voice_event_cb)
            {
                g_voice_event_cb(VB6824_EVT_OTA_ENTER, 0, g_voice_event_cb_arg);
            }
            break;
        }
        if (jl_ws_is_start()==1)
        {
            break;
        }
#endif
        if(g_voice_command_cb){
            g_voice_command_cb((char *)frame->data, frame->len, g_voice_command_cb_arg);
        }
        break;
    }
#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
    case VB6824_CMD_RECV_OTA:
        s_mode = VB6824_MODE_OTA;
        if (g_voice_event_cb)
        {
            g_voice_event_cb(VB6824_EVT_OTA_START, 0, g_voice_event_cb_arg);
        }
        jl_ota_start(vb_ota_evt_cb);
        break;
#endif
    case VB6824_CMD_RECV_WAKEUP_WORD:
        s_wait_fresh_wakeup_word = 0;    
        ESP_LOGI(TAG, "VB6824_CMD_SEND_GET_WAKEUP_WORD: %04x, len: %d :%.*s", frame->cmd, frame->len, frame->len, frame->data);
        memset(s_wakeup_word, 0, sizeof(s_wakeup_word));
        strncpy(s_wakeup_word, (char*)frame->data, frame->len);
        break;
    
    default:
        break;
    }
}

char *vb6824_get_wakeup_word(){
    return s_wakeup_word;
}

void vb6824_audio_enable_input(bool enable){
    if (enable == g_input_enabled) {
        return;
    }

    g_input_enabled = enable;

    if(g_input_enabled == false){
        xSemaphoreTake(g_rx_mux, portMAX_DELAY);
        __drain_rx_ringbuffer();
        xSemaphoreGive(g_rx_mux);
    }

}

void vb6824_audio_enable_output(bool enable){
    if (enable == g_output_enabled) {
        return;
    }

    g_output_enabled = enable;
    if(g_output_enabled == false){
        __drain_tx_ringbuffer();
    }
}

void vb6824_register_voice_command_cb(vb_voice_command_cb_t cb, void *arg){
    g_voice_command_cb = cb;
    g_voice_command_cb_arg = arg;
}

void vb6824_register_event_cb(vb_voice_event_cb_t cb, void *arg){
    g_voice_event_cb_arg = arg;
    g_voice_event_cb = cb;
}

void vb6824_audio_set_output_volume(uint8_t volume){
    uint8_t target_level = __volume_percent_to_hw_level(volume);
    if (!g_volume_level_inited) {
        g_volume_level = target_level;
        g_volume_level_inited = true;
        __frame_send(VB6824_CMD_SEND_VOLUM, &g_volume_level, 1);
        return;
    }

    if (target_level == g_volume_level) {
        return;
    }

    int step = (target_level > g_volume_level) ? 1 : -1;
    bool can_delay = (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING);
    while (g_volume_level != target_level) {
        g_volume_level = (uint8_t)((int)g_volume_level + step);
        __frame_send(VB6824_CMD_SEND_VOLUM, &g_volume_level, 1);
        if (can_delay && g_volume_level != target_level) {
            vTaskDelay(pdMS_TO_TICKS(VOLUME_RAMP_DELAY_MS));
        }
    }
}

void vb6824_audio_write(uint8_t *data, uint16_t len){
    if (!g_output_enabled || g_tx_ringbuffer == NULL || data == NULL || len == 0) {
        return;
    }

    // 16k/16bit/mono ~= 32 bytes/ms; wait roughly one frame time + margin.
    TickType_t wait_ticks = pdMS_TO_TICKS((len + 31) / 32 + 10);
    if (wait_ticks < 1) {
        wait_ticks = 1;
    }
    if (xRingbufferSend(g_tx_ringbuffer, (void *)data, len, wait_ticks) != pdTRUE) {
        // Still full: drop one stale chunk and retry once to keep stream progressing.
        size_t item_size = 0;
        uint8_t *item = __tx_ringbuffer_receive(0, &item_size);
        if (item != NULL) {
            vRingbufferReturnItem(g_tx_ringbuffer, (void *)item);
        }
        if (xRingbufferSend(g_tx_ringbuffer, (void *)data, len, pdMS_TO_TICKS(5)) != pdTRUE) {
            TickType_t now = xTaskGetTickCount();
            if ((now - g_last_tx_drop_log_tick) >= pdMS_TO_TICKS(1000)) {
                g_last_tx_drop_log_tick = now;
                ESP_LOGW(TAG, "tx ringbuffer still full, drop audio len:%u", len);
            }
        }
    }
}

uint16_t vb6824_audio_read(uint8_t *data, uint16_t size){
    if (!g_input_enabled || g_rx_ringbuffer == NULL || data == NULL || size == 0) {
        return 0;
    }

    const TickType_t start_tick = xTaskGetTickCount();
    const TickType_t max_wait_ticks = pdMS_TO_TICKS(200);
    size_t item_size = 0;
    while (g_input_enabled) {
        xSemaphoreTake(g_rx_mux, portMAX_DELAY);
        uint8_t *item = __rx_ringbuffer_receive(pdMS_TO_TICKS(30), &item_size, size);
        if (item != NULL && item_size > 0) {
            if(size >= item_size){
                memcpy(data, item, item_size);
            }else{
                ESP_LOGE(TAG, "size is too small");
                item_size = 0;
            }
            vRingbufferReturnItem(g_rx_ringbuffer, (void *)item);
            xSemaphoreGive(g_rx_mux);
            return (uint16_t)item_size;
        }
        xSemaphoreGive(g_rx_mux);

        if ((xTaskGetTickCount() - start_tick) >= max_wait_ticks) {
            break;
        }
    }
    return 0;
}

#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1

static void __start_ota_timer_cb(void* arg){
    if (s_mode != VB6824_MODE_OTA)
    {
        uint8_t ota_data = 0x01;
        __frame_send(VB6824_CMD_SEND_OTA, &ota_data, 1);
        esp_timer_start_once(start_ota_timer, 500000);
    }
}

int vb6824_ota(const char* code, jl_ota_event_t evt_cb){
    ESP_LOGW(TAG, "vb6824_ota:%s",  code);
    s_ota_evt = evt_cb;    
    jl_ota_set_code(code);
    if (s_wait_fresh_wakeup_word)
    {
        if (g_voice_event_cb)
        {
            g_voice_event_cb(VB6824_EVT_OTA_START, 0, g_voice_event_cb_arg);
        }
        
        jl_ota_start(vb_ota_evt_cb);
        s_mode = VB6824_MODE_OTA;
        return 1;
    }
    s_wait_fresh_wakeup_word = 1;
    uint8_t ota_data = 0x01;
    __frame_send(VB6824_CMD_SEND_OTA, &ota_data, 1);
    if (start_ota_timer ==  NULL)
    {    
        esp_timer_create_args_t timer_args = {
            .callback = __start_ota_timer_cb,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "start_ota",
            .skip_unhandled_events = true,
        };
        esp_timer_create(&timer_args, &start_ota_timer);
    }

    if(start_ota_timer){
        esp_timer_start_once(start_ota_timer, 500000);
    }else{
        ESP_LOGE(TAG, "send_timer is null");
        return 0;
    }
    
    return 1;
}


#endif
void __check_vb_timer_cb(void *arg){
    static uint8_t times = 0;
    if (s_wait_fresh_wakeup_word)
    {
        if (times>=20)
        {
#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
            if(s_wait_vb_hello && g_voice_event_cb){
                g_voice_event_cb(VB6824_EVT_OTA_ENTER, 1, g_voice_event_cb_arg);
            }
#endif
            return;
        }
        times++;
        uint8_t test = 1;
        __frame_send(VB6824_CMD_SEND_GET_WAKEUP_WORD, &test, 1);
        esp_timer_start_once(check_wakeword, 200*1000);
    }
}

bool vb6824_is_support_ota(){
#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
    if (s_wait_vb_hello==0 && s_wait_fresh_wakeup_word==1)
    {
        return false;
    }
    return true;
#else
    return false;
#endif
}

void vb6824_deep_sleep_start(void){
    ESP_LOGW(TAG, "vb6824_deep_sleep_start");
    __frame_send(VB6824_CMD_SEND_DEEP_SLEEP, NULL, 0);
}

void vb6824_init(gpio_num_t tx, gpio_num_t rx){
    __uart_init(tx, rx);

#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
    jl_set_uart_port(UART_NUM);
#endif

    g_rx_mux = xSemaphoreCreateMutex();
    g_tx_mux = xSemaphoreCreateMutex();
    if (g_rx_mux == NULL || g_tx_mux == NULL) {
        ESP_LOGE(TAG, "create mutex failed");
        return;
    }

#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS)
    g_rx_ringbuffer = __create_ringbuffer(RECV_BUF_LENGTH, RINGBUF_TYPE_NOSPLIT, "rx");
    g_tx_ringbuffer = __create_ringbuffer(SEND_BUF_LENGTH, RINGBUF_TYPE_NOSPLIT, "tx");
#elif defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K)
    g_rx_ringbuffer = __create_ringbuffer(RECV_BUF_LENGTH, RINGBUF_TYPE_NOSPLIT, "rx");
    g_tx_ringbuffer = __create_ringbuffer(SEND_BUF_LENGTH, RINGBUF_TYPE_BYTEBUF, "tx");
#else
    g_rx_ringbuffer = __create_ringbuffer(RECV_BUF_LENGTH, RINGBUF_TYPE_BYTEBUF, "rx");
    g_tx_ringbuffer = __create_ringbuffer(SEND_BUF_LENGTH, RINGBUF_TYPE_BYTEBUF, "tx");
#endif
    if (g_rx_ringbuffer == NULL || g_tx_ringbuffer == NULL) {
        ESP_LOGE(TAG, "create ringbuffer failed");
        return;
    }

    uint8_t test = 1;
    __frame_send(VB6824_CMD_SEND_GET_WAKEUP_WORD, &test, 1);
    
    esp_timer_create_args_t check_timer_args = {
        .callback = __check_vb_timer_cb,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vb_check",
        .skip_unhandled_events = true,
    };
    esp_timer_create(&check_timer_args, &check_wakeword);
    if(check_wakeword){
        esp_timer_start_once(check_wakeword, 200*1000);
    }else{
        ESP_LOGE(TAG, "send_timer is null");
    }

#ifdef CONFIG_VB6824_SEND_USE_TASK
    __create_task_with_psram_stack(__send_task, "__send_task", CONFIG_VB6824_SEND_TASK_STACK_SIZE, NULL, 9);
#else
    esp_timer_handle_t send_timer = NULL;
    esp_timer_create_args_t timer_args = {
        .callback = __send_timer_cb,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vb_send",
        .skip_unhandled_events = true,
    };
    esp_timer_create(&timer_args, &send_timer);
    if(send_timer){
        esp_timer_start_periodic(send_timer, AUDIO_SEND_CHENK_MS*1000);
    }else{
        ESP_LOGE(TAG, "send_timer is null");
    }
#endif
}
