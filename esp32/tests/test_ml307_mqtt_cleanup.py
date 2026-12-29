#!/usr/bin/env python3
"""Run the real ML307 MQTT adapter against a modem that survives ESP reboot."""
from pathlib import Path
import subprocess
import tempfile

repo = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='ml307-mqtt-cleanup-') as directory:
    work = Path(directory)
    def put(name, text):
        p = work / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text)
    put('freertos/FreeRTOS.h', '''#pragma once
#include <cstdint>
#define BIT0 1
#define BIT1 2
#define BIT2 4
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(x) (x)
''')
    put('freertos/task.h', '#pragma once\n')
    put('freertos/event_groups.h', '''#pragma once
#include "FreeRTOS.h"
using EventBits_t = uint32_t;
using EventGroupHandle_t = uint32_t*;
inline auto xEventGroupCreate() { return new uint32_t(0); }
inline void vEventGroupDelete(EventGroupHandle_t g) { delete g; }
inline auto xEventGroupSetBits(EventGroupHandle_t g, uint32_t b) { return *g |= b; }
inline auto xEventGroupClearBits(EventGroupHandle_t g, uint32_t b) { auto old=*g; *g &= ~b; return old; }
inline auto xEventGroupWaitBits(EventGroupHandle_t g,uint32_t b,int clear,int,int) {
 auto result=*g & b; if(clear) *g &= ~result; return result;
}
''')
    put('esp_log.h', '''#pragma once
#include <cstdio>
#define ESP_LOGI(tag, ...) do { (void)tag; if(false) std::printf(__VA_ARGS__); } while(0)
#define ESP_LOGW ESP_LOGI
#define ESP_LOGE ESP_LOGI
''')
    put('at_uart.h', r'''#pragma once
#include <functional>
#include <string>
#include <list>
#include <vector>
#include <memory>
struct AtArgumentValue { std::string string_value; int int_value=0; };
using UrcCallback=std::function<void(const std::string&,const std::vector<AtArgumentValue>&)>;
class AtUart {
public:
 std::list<UrcCallback> callbacks;
 std::vector<std::string> commands;
 bool module_connected=false, module_reconnecting=false;
 auto RegisterUrcCallback(UrcCallback cb) { return callbacks.insert(callbacks.end(),cb); }
 void UnregisterUrcCallback(std::list<UrcCallback>::iterator i) { callbacks.erase(i); }
 void State(int state) {
  auto copy=callbacks;
  for(auto& cb:copy) cb("MQTTURC",{{"conn"},{"",0},{"",state}});
 }
 bool SendCommand(const std::string& cmd) {
  commands.push_back(cmd);
  if(cmd=="AT+MQTTSTATE=0") {
   for(auto& cb:callbacks) cb("MQTTSTATE",{{"",module_connected?2:3}});
  } else if(cmd.rfind("AT+MQTTCONN=",0)==0) {
   module_connected=true; module_reconnecting=false; State(0);
  } else if(cmd=="AT+MQTTDISC=0") {
   module_connected=false; module_reconnecting=false; State(2);
  }
  return true;
 }
 bool SendCommandWithData(const std::string&,int,bool,const char*,size_t) { return true; }
 std::string DecodeHex(const std::string& value) { return value; }
};
''')
    put('test.cc', r'''#include "ml307_mqtt.h"
#include <cassert>
#include <algorithm>
#include <iostream>
int main() {
 for(bool reconnecting:{false,true}) {
  auto uart=std::make_shared<AtUart>();
  int disconnect_notifications=0;
  {
   Ml307Mqtt mqtt(uart,0);
   mqtt.OnDisconnected([&]{ ++disconnect_notifications; });
   assert(mqtt.Connect("broker",8883,"unique-device","user","password"));
   assert(uart->module_connected);
   if(reconnecting) {
    uart->module_connected=false;
    uart->module_reconnecting=true;
    uart->State(1);
   }
  }
  // Destroying the ESP object must release the modem-side session even if
  // an autonomous reconnect is pending. Wi-Fi must then own this identity.
  assert(std::count(uart->commands.begin(),uart->commands.end(),"AT+MQTTDISC=0")==1);
  assert(!uart->module_connected && !uart->module_reconnecting);
  assert(uart->callbacks.empty());
  assert(disconnect_notifications==0);
 }
 {
  auto uart=std::make_shared<AtUart>();
  Ml307Mqtt mqtt(uart,0);
  assert(mqtt.Connect("broker",1883,"device","user","password"));
  mqtt.Disconnect();
  assert(!uart->module_connected);
  assert(!mqtt.IsConnected());
  assert(mqtt.Connect("broker",1883,"device","user","password"));
  assert(uart->module_connected);
 }
 std::cout<<"ML307 teardown cancels connected/reconnecting sessions; explicit reconnect passes\n";
}
''')
    exe=work/'check'
    subprocess.run(['g++','-std=c++17','-fsanitize=address,undefined','-fno-omit-frame-pointer','-g',
                    '-I'+str(work),'-I'+str(repo/'components/78__esp-ml307/include'),
                    '-I'+str(repo/'components/78__esp-ml307/src/ml307'),
                    str(repo/'components/78__esp-ml307/src/ml307/ml307_mqtt.cc'),str(work/'test.cc'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
