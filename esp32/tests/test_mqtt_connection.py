#!/usr/bin/env python3
"""Exercise the real Wi-Fi MQTT adapter and protocol with simulated IDF events.

Requires a host C/C++ compiler and the ESP-IDF cJSON sources (IDF_PATH, or the
SDK path recorded in build/project_description.json). Crypto and hardware are
stubbed; connection lifecycle, retry timers, and JSON handshakes run real code.
"""
import json
import os
from pathlib import Path
import subprocess
import tempfile

repo = Path(__file__).resolve().parents[1]
idf_path = os.environ.get('IDF_PATH')
if not idf_path:
    idf_path = json.loads((repo / 'build/project_description.json').read_text())['idf_path']
cjson = Path(idf_path) / 'components/json/cJSON'

with tempfile.TemporaryDirectory(prefix='mqtt-connection-test-') as task_temp:
    work = Path(task_temp)

    def stub(name, source):
        path = work / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source)

    stub('freertos/FreeRTOS.h', r'''
#pragma once
#include <cstdint>
#include <memory>
#define BIT0 1
#define BIT1 2
#define BIT2 4
#define BIT3 8
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(value) (value)
''')
    stub('freertos/task.h', '#pragma once\n')
    stub('freertos/event_groups.h', r'''
#pragma once
#include "FreeRTOS.h"
#include <functional>
using EventBits_t = uint32_t;
struct EventGroup { EventBits_t bits = 0; };
using EventGroupHandle_t = EventGroup*;
inline std::function<void()> wait_hook;
inline int empty_waits = 0;
inline auto xEventGroupCreate() { return new EventGroup; }
inline void vEventGroupDelete(EventGroupHandle_t group) { delete group; }
inline auto xEventGroupSetBits(EventGroupHandle_t group, EventBits_t bits) { return group->bits |= bits; }
inline auto xEventGroupClearBits(EventGroupHandle_t group, EventBits_t bits) {
    auto old = group->bits; group->bits &= ~bits; return old;
}
inline EventBits_t xEventGroupWaitBits(EventGroupHandle_t group, EventBits_t bits, int clear, int, int) {
    if (wait_hook) { auto hook = std::move(wait_hook); wait_hook = {}; hook(); }
    auto result = group->bits & bits;
    if (!result) ++empty_waits;
    if (clear) group->bits &= ~bits;
    return result;
}
''')
    stub('esp_log.h', r'''
#pragma once
#include <cstdio>
#define ESP_LOGI(tag, ...) do { (void)(tag); if (false) std::printf(__VA_ARGS__); } while (0)
#define ESP_LOGW ESP_LOGI
#define ESP_LOGE ESP_LOGI
''')
    stub('mqtt_client.h', r'''
#pragma once
#include <cassert>
#include <functional>
#include <string>
#include <cstdint>
using esp_err_t = int;
using esp_event_base_t = const char*;
using esp_event_handler_t = void(*)(void*, esp_event_base_t, int32_t, void*);
constexpr int ESP_OK = 0, ESP_FAIL = -1;
inline const char* esp_err_to_name(int) { return "test error"; }
enum { MQTT_EVENT_ANY, MQTT_EVENT_CONNECTED, MQTT_EVENT_DISCONNECTED, MQTT_EVENT_DATA,
       MQTT_EVENT_BEFORE_CONNECT, MQTT_EVENT_SUBSCRIBED, MQTT_EVENT_ERROR };
enum { MQTT_TRANSPORT_OVER_SSL, MQTT_TRANSPORT_OVER_TCP };
struct esp_mqtt_client_config_t {
    struct {
        struct { const char* hostname; int port, transport; } address;
        struct { int(*crt_bundle_attach)(void*); } verification;
    } broker;
    struct {
        const char *client_id, *username;
        struct { const char* password; } authentication;
    } credentials;
    struct { int keepalive; } session;
    struct { bool disable_auto_reconnect; } network;
};
struct Error {
    int error_type = 1, esp_tls_last_esp_err = -1, esp_tls_stack_err = 0,
        esp_tls_cert_verify_flags = 0, esp_transport_sock_errno = 119, connect_return_code = 0;
};
struct esp_mqtt_event_t {
    const char *topic = "test", *data = "";
    int topic_len = 4, data_len = 0, total_data_len = 0;
    Error* error_handle = nullptr;
};
struct Client { esp_event_handler_t handler = nullptr; void* arg = nullptr; };
using esp_mqtt_client_handle_t = Client*;
enum class Outcome { Connected, InitFailure, RegisterFailure, StartFailure, Error, Timeout };
inline Outcome outcome = Outcome::Connected;
inline Client* current_client = nullptr;
inline int live_clients = 0, starts = 0, configured_keepalive = 0, message_id = 0;
inline bool automatic_reconnect = false;
inline std::function<void()> publish_hook;
inline void emit(int event_id, esp_mqtt_event_t event = {}) {
    if (current_client && current_client->handler)
        current_client->handler(current_client->arg, "MQTT", event_id, &event);
}
inline auto esp_mqtt_client_init(const esp_mqtt_client_config_t* config) -> Client* {
    configured_keepalive = config->session.keepalive;
    automatic_reconnect = !config->network.disable_auto_reconnect;
    if (outcome == Outcome::InitFailure) return nullptr;
    ++live_clients; return current_client = new Client;
}
inline int esp_mqtt_client_register_event(Client* client, int, esp_event_handler_t handler, void* arg) {
    if (outcome == Outcome::RegisterFailure) return ESP_FAIL;
    client->handler = handler; client->arg = arg; return ESP_OK;
}
inline int esp_mqtt_client_unregister_event(Client* client, int, esp_event_handler_t handler) {
    assert(handler);
    if (client->handler == handler) client->handler = nullptr;
    return ESP_OK;
}
inline int esp_mqtt_client_start(Client*) {
    ++starts;
    if (outcome == Outcome::StartFailure) return ESP_FAIL;
    if (outcome == Outcome::Connected) emit(MQTT_EVENT_CONNECTED);
    if (outcome == Outcome::Error) {
        Error error; esp_mqtt_event_t event; event.error_handle = &error;
        emit(MQTT_EVENT_ERROR, event); emit(MQTT_EVENT_DISCONNECTED);
    }
    return ESP_OK;
}
inline int esp_mqtt_client_stop(Client* client) {
    assert(client); emit(MQTT_EVENT_DISCONNECTED); return ESP_OK;
}
inline int esp_mqtt_client_destroy(Client* client) {
    assert(client); delete client; current_client = nullptr; --live_clients; return ESP_OK;
}
inline int esp_mqtt_client_publish(Client*, const char*, const char*, int, int, int) {
    if (publish_hook) { auto hook = std::move(publish_hook); publish_hook = {}; hook(); }
    return message_id;
}
inline int esp_mqtt_client_subscribe_single(Client*, const char*, int) { return message_id; }
inline int esp_mqtt_client_unsubscribe(Client*, const char*) { return message_id; }
''')
    stub('esp_crt_bundle.h', '#pragma once\ninline int esp_crt_bundle_attach(void*) { return 0; }\n')
    stub('esp_timer.h', r'''
#pragma once
#include "mqtt_client.h"
struct esp_timer_create_args_t { void(*callback)(void*); void* arg; };
struct Timer { esp_timer_create_args_t args; bool active = false; uint64_t delay_us = 0; };
using esp_timer_handle_t = Timer*;
inline Timer* retry_timer = nullptr;
inline int esp_timer_create(const esp_timer_create_args_t* args, Timer** timer) {
    *timer = retry_timer = new Timer{*args}; return ESP_OK;
}
inline bool esp_timer_is_active(Timer* timer) { return timer->active; }
inline int esp_timer_start_once(Timer* timer, uint64_t delay) {
    if (timer->active) return ESP_FAIL;
    timer->active = true; timer->delay_us = delay; return ESP_OK;
}
inline int esp_timer_stop(Timer* timer) { timer->active = false; return ESP_OK; }
inline int esp_timer_delete(Timer* timer) { delete timer; retry_timer = nullptr; return ESP_OK; }
inline void fire_retry() {
    assert(retry_timer->active); retry_timer->active = false;
    retry_timer->args.callback(retry_timer->args.arg);
}
''')
    stub('application.h', r'''
#pragma once
#include <functional>
#include <deque>
#define OPUS_FRAME_DURATION_MS 60
enum DeviceState { kDeviceStateIdle, kDeviceStateUpgrading };
class Application {
    std::deque<std::function<void()>> tasks;
public:
    DeviceState state = kDeviceStateIdle;
    static Application& GetInstance() { static Application app; return app; }
    DeviceState GetDeviceState() { return state; }
    void Schedule(std::function<void()> task) { tasks.push_back(std::move(task)); }
    void Run() {
        while (!tasks.empty()) { auto task = std::move(tasks.front()); tasks.pop_front(); task(); }
    }
};
''')
    stub('settings.h', r'''
#pragma once
#include <string>
class Settings {
public:
    Settings(const char*, bool) {}
    std::string GetString(const char* key) {
        return std::string(key) == "endpoint" ? "test.example:8883" : "test";
    }
    int GetInt(const char*, int fallback) { return fallback; }
};
''')
    stub('assets/lang_config.h', r'''
#pragma once
namespace Lang::Strings {
inline const char *SERVER_NOT_FOUND = "not found", *SERVER_NOT_CONNECTED = "not connected",
    *SERVER_ERROR = "server error", *SERVER_TIMEOUT = "timeout";
}
''')
    stub('mbedtls/aes.h', r'''
#pragma once
#include <cstddef>
#include <cstring>
struct mbedtls_aes_context {};
inline void mbedtls_aes_init(mbedtls_aes_context*) {}
inline int mbedtls_aes_setkey_enc(mbedtls_aes_context*, const unsigned char*, unsigned int) { return 0; }
inline int mbedtls_aes_crypt_ctr(mbedtls_aes_context*, size_t size, size_t*, unsigned char*,
    unsigned char*, const unsigned char* input, unsigned char* output) {
    std::memcpy(output, input, size); return 0;
}
''')
    stub('board.h', r'''
#pragma once
#include <memory>
#include "esp_mqtt.h"
#include "udp.h"
inline int udp_destroyed = 0, udp_sent = 0;
class TestUdp : public Udp {
public:
    ~TestUdp() { ++udp_destroyed; }
    bool Connect(const std::string&, int) override { return connected_ = true; }
    void Disconnect() override { connected_ = false; }
    int Send(const std::string& data) override { ++udp_sent; return data.size(); }
};
class TestNetwork {
public:
    std::unique_ptr<Mqtt> CreateMqtt(int) { return std::make_unique<EspMqtt>(); }
    std::unique_ptr<Udp> CreateUdp(int) { return std::make_unique<TestUdp>(); }
};
class Board {
    TestNetwork network;
public:
    static Board& GetInstance() { static Board board; return board; }
    TestNetwork* GetNetwork() { return &network; }
};
''')
    stub('test.cc', r'''
#include "esp_mqtt.h"
#include "mqtt_protocol.h"
#include "application.h"
#include "board.h"
#include <iostream>

bool connect(EspMqtt& mqtt) { return mqtt.Connect("test.example", 8883, "test-id", "user", "password"); }
void adapter_lifecycle() {
    { EspMqtt unused; unused.Disconnect(); }
    assert(live_clients == 0);
    EspMqtt mqtt;
    int connected = 0, disconnected = 0;
    mqtt.OnConnected([&] { assert(mqtt.IsConnected()); ++connected; });
    mqtt.OnDisconnected([&] { assert(!mqtt.IsConnected()); ++disconnected; });
    mqtt.SetKeepAlive(37);
    assert(connect(mqtt));
    assert(configured_keepalive == 37 && !automatic_reconnect && connected == 1);
    for (int id : {0, 17, -1}) {
        message_id = id;
        assert(mqtt.Publish("topic", "payload", 1) == (id >= 0));
        assert(mqtt.Subscribe("topic", 1) == (id >= 0));
        assert(mqtt.Unsubscribe("topic") == (id >= 0));
    }
    message_id = 0;
    emit(MQTT_EVENT_ERROR); // Missing error details must be safe.
    emit(MQTT_EVENT_DISCONNECTED);
    assert(disconnected == 1 && !mqtt.IsConnected());
    assert(!mqtt.Publish("topic", "payload"));
    assert(connect(mqtt)); // A prior error/disconnect must not poison the next wait.
    assert(connected == 2);
    mqtt.Disconnect(); mqtt.Disconnect();
    assert(disconnected == 1 && live_clients == 0);
    for (auto failure : {Outcome::InitFailure, Outcome::RegisterFailure,
                         Outcome::StartFailure, Outcome::Error, Outcome::Timeout}) {
        outcome = failure;
        assert(!connect(mqtt));
        assert(!mqtt.IsConnected() && live_clients == 0);
        outcome = Outcome::Connected;
        assert(connect(mqtt));
        mqtt.Disconnect();
    }
}

void expect_retry(int seconds) {
    assert(retry_timer->active && retry_timer->delay_us == uint64_t(seconds) * 1000000);
}
void protocol_retries() {
    auto& app = Application::GetInstance();
    MqttProtocol protocol;
    int connected = 0, disconnected = 0, errors = 0;
    protocol.OnConnected([&] { ++connected; });
    protocol.OnDisconnected([&] { ++disconnected; });
    protocol.OnNetworkError([&](const std::string&) { ++errors; });
    outcome = Outcome::InitFailure;
    assert(!protocol.Start()); expect_retry(10);
    for (int delay : {20, 40, 60, 60}) {
        fire_retry(); app.Run(); expect_retry(delay);
    }
    assert(errors == 0); // Background retries do not repeatedly alert the user.
    outcome = Outcome::Error;
    fire_retry(); app.Run(); expect_retry(60);
    outcome = Outcome::Connected;
    fire_retry(); app.Run();
    assert(connected == 1 && configured_keepalive == 240 && !retry_timer->active);
    emit(MQTT_EVENT_DISCONNECTED); app.Run();
    assert(disconnected == 2); expect_retry(10); // Failure above also emitted a disconnect.
    app.state = kDeviceStateUpgrading;
    int previous_starts = starts;
    fire_retry(); app.Run(); expect_retry(20);
    assert(starts == previous_starts);
    app.state = kDeviceStateIdle;
    fire_retry(); app.Run();
    assert(connected == 2 && !retry_timer->active);
}

void protocol_audio_disconnect() {
    auto& app = Application::GetInstance();
    MqttProtocol protocol;
    outcome = Outcome::Connected;
    assert(protocol.Start());
    const std::string hello = R"({"type":"hello","transport":"udp","session_id":"session-1",
        "udp":{"server":"test.example","port":9000,"key":"00000000000000000000000000000000",
        "nonce":"01000000000000000000000000000000"}})";
    publish_hook = [&] {
        esp_mqtt_event_t event; event.data = hello.data();
        event.data_len = event.total_data_len = hello.size(); emit(MQTT_EVENT_DATA, event);
    };
    assert(protocol.OpenAudioChannel());
    assert(protocol.IsAudioChannelOpened() && protocol.session_id() == "session-1");
    int previous_destroyed = udp_destroyed;
    emit(MQTT_EVENT_DISCONNECTED);
    assert(udp_destroyed == previous_destroyed); // Never send AT commands on the URC receive task.
    assert(!protocol.IsAudioChannelOpened() && protocol.session_id().empty());
    app.Run();
    assert(!protocol.IsAudioChannelOpened() && protocol.session_id().empty());
    assert(udp_destroyed == previous_destroyed + 1); expect_retry(10);
    assert(!protocol.SendAudio(std::make_unique<AudioStreamPacket>()));
    // A user retry reconnects immediately and cancels the pending background retry.
    publish_hook = [] { emit(MQTT_EVENT_DISCONNECTED); };
    int previous_waits = empty_waits;
    assert(!protocol.OpenAudioChannel());
    assert(empty_waits == previous_waits); // FIN interrupts the hello wait immediately.
    app.Run(); expect_retry(10);
}

void protocol_destroy_with_queued_retry() {
    auto& app = Application::GetInstance();
    outcome = Outcome::InitFailure;
    {
        MqttProtocol protocol;
        assert(!protocol.Start());
        fire_retry(); // The application has not run the queued retry yet.
    }
    app.Run(); // OTA/reboot must not leave a callback pointing at freed memory.
    outcome = Outcome::Connected;
    {
        MqttProtocol protocol;
        assert(protocol.Start());
        emit(MQTT_EVENT_DISCONNECTED); // Also queues retry scheduling.
    }
    app.Run();
}

void protocol_late_goodbye() {
    auto& app = Application::GetInstance();
    MqttProtocol protocol;
    outcome = Outcome::Connected;
    assert(protocol.Start());
    int closed = 0;
    protocol.OnAudioChannelClosed([&] { ++closed; });
    auto deliver = [](const std::string& json) {
        esp_mqtt_event_t event; event.data = json.data();
        event.data_len = event.total_data_len = json.size(); emit(MQTT_EVENT_DATA, event);
    };
    auto open = [&](const char* session) {
        publish_hook = [&] {
            deliver(std::string(R"({"type":"hello","transport":"udp","session_id":")") + session +
                R"(","udp":{"server":"test.example","port":9000,"key":"00000000000000000000000000000000","nonce":"01000000000000000000000000000000"}})");
        };
        assert(protocol.OpenAudioChannel());
    };
    open("old-session");
    auto old_generation = protocol.audio_generation();
    deliver(R"({"type":"goodbye","session_id":"old-session"})");
    protocol.CloseAudioChannel();
    assert(closed == 1);
    protocol.CloseAudioChannel();
    assert(closed == 1); // Repeated music cleanup must not reset chat again.
    open("new-session");
    auto stale_packet = std::make_unique<AudioStreamPacket>();
    stale_packet->session_generation = old_generation;
    int sent = udp_sent;
    assert(protocol.SendAudio(std::move(stale_packet)));
    assert(udp_sent == sent); // An old queued frame must not reach the new UDP session.
    app.Run(); // The old goodbye was queued before the new session opened.
    assert(protocol.IsAudioChannelOpened() && protocol.session_id() == "new-session");
    assert(closed == 1);
    deliver(R"({"type":"goodbye","session_id":"new-session"})");
    app.Run();
    assert(!protocol.IsAudioChannelOpened() && closed == 2);
}

int main() {
    adapter_lifecycle();
    protocol_retries();
    protocol_audio_disconnect();
    protocol_destroy_with_queued_retry();
    protocol_late_goodbye();
    assert(live_clients == 0 && retry_timer == nullptr);
    std::cout << "MQTT adapter lifecycle, retry backoff, and audio disconnect scenarios passed\n";
}
''')
    sanitizers = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
    subprocess.run(['cc', *sanitizers, '-c', str(cjson / 'cJSON.c'),
                    '-o', str(work / 'cjson.o')], check=True)
    component = repo / 'components/78__esp-ml307'
    subprocess.run(['c++', '-std=c++17', *sanitizers, '-include', 'memory',
                    '-I' + str(work), '-I' + str(cjson),
                    '-I' + str(component / 'src/esp'), '-I' + str(component / 'include'),
                    '-I' + str(repo / 'main/protocols'), str(work / 'test.cc'),
                    str(component / 'src/esp/esp_mqtt.cc'),
                    str(repo / 'main/protocols/mqtt_protocol.cc'),
                    str(repo / 'main/protocols/protocol.cc'), str(work / 'cjson.o'),
                    '-o', str(work / 'test')], check=True)
    subprocess.run([str(work / 'test')], check=True)
