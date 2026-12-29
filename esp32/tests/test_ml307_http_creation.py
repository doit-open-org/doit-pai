#!/usr/bin/env python3
"""Exercise the real ML307 HTTP transport with a simulated AT response stream."""
from pathlib import Path
import subprocess
import tempfile

repo = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='ml307-http-test-') as task_temp:
    work = Path(task_temp)
    (work / 'freertos').mkdir()
    (work / 'freertos/FreeRTOS.h').write_text(r'''
#pragma once
#include <atomic>
#include <cstdint>
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(value) (value)
inline void vTaskDelay(int) {}
''')
    (work / 'freertos/event_groups.h').write_text(r'''
#pragma once
#include "FreeRTOS.h"
struct EventGroup {std::atomic<uint32_t> bits{0};};
using EventGroupHandle_t = EventGroup*;
inline EventGroupHandle_t xEventGroupCreate(){return new EventGroup;}
inline void vEventGroupDelete(EventGroupHandle_t group){delete group;}
inline uint32_t xEventGroupSetBits(EventGroupHandle_t group,uint32_t bits){return group->bits.fetch_or(bits)|bits;}
inline uint32_t xEventGroupClearBits(EventGroupHandle_t group,uint32_t bits){return group->bits.fetch_and(~bits);}
inline uint32_t xEventGroupWaitBits(EventGroupHandle_t group,uint32_t bits,int clear,int,int){return (clear?group->bits.fetch_and(~bits):group->bits.load())&bits;}
''')
    (work / 'esp_log.h').write_text(r'''
#pragma once
#define ESP_LOGE(tag, ...) ((void)(tag))
#define ESP_LOGW(tag, ...) ((void)(tag))
#define ESP_LOGI(tag, ...) ((void)(tag))
''')
    (work / 'at_uart.h').write_text(r'''
#pragma once
#include <list>
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <mutex>
#include <chrono>
#include <thread>
struct AtArgumentValue {
 enum class Type{String,Integer};
 Type type=Type::Integer;
 int int_value=0;
 std::string string_value;
 explicit AtArgumentValue(int value):int_value(value){}
 explicit AtArgumentValue(const std::string& value):type(Type::String),string_value(value){}
};
using UrcCallback=std::function<void(const std::string&,const std::vector<AtArgumentValue>&)>;
class AtUart {
 std::list<UrcCallback> callbacks;
 std::mutex command_mutex;
 int next_id=0;
public:
 std::vector<int> deleted_ids, requested_ids;
 bool fail_create=false;
 std::list<UrcCallback>::iterator RegisterUrcCallback(UrcCallback callback){callbacks.push_back(callback);return std::prev(callbacks.end());}
 void UnregisterUrcCallback(std::list<UrcCallback>::iterator callback){callbacks.erase(callback);}
 void Emit(const std::string& command,const std::vector<AtArgumentValue>& args){for(auto& callback:callbacks)callback(command,args);}
 bool SendCommand(const std::string& command){
  std::lock_guard<std::mutex> lock(command_mutex);
  if(command.find("AT+MHTTPCREATE=")==0){
   if(fail_create){fail_create=false;return false;}
   std::this_thread::sleep_for(std::chrono::milliseconds(20));
   Emit("MHTTPCREATE",{AtArgumentValue(next_id++)});
  } else if(command.find("AT+MHTTPREQUEST=")==0){
   int id=std::stoi(command.substr(16));requested_ids.push_back(id);
   Emit("MHTTPURC",{AtArgumentValue(std::string("header")),AtArgumentValue(id),AtArgumentValue(200),AtArgumentValue(0),AtArgumentValue(std::string("Content-Length: 0\r\n"))});
  } else if(command.find("AT+MHTTPDEL=")==0){deleted_ids.push_back(std::stoi(command.substr(12)));}
  return true;
 }
 bool SendCommandWithData(const std::string&,int,bool,const char*,size_t){return true;}
 void DecodeHexAppend(std::string& dest,const char* source,size_t length){dest.append(source,length);}
 std::string DecodeHex(const std::string& source){return source;}
 std::string EncodeHex(const std::string& source){return source;}
};
''')
    (work / 'test.cc').write_text(r'''
#include "ml307_http.h"
#include <cassert>
#include <algorithm>
#include <iostream>
#include <thread>
void sequential(){
 auto uart=std::make_shared<AtUart>();
 Ml307Http first(uart),second(uart);
 assert(first.Open("GET","https://first.example/report"));
 assert(first.GetStatusCode()==200);
 assert(second.Open("GET","https://second.example/activate"));
 assert(second.GetStatusCode()==200);
 first.Close();second.Close();
 assert((uart->requested_ids==std::vector<int>{0,1}));
 assert((uart->deleted_ids==std::vector<int>{0,1}));
}
void concurrent(){
 auto uart=std::make_shared<AtUart>();
 Ml307Http first(uart),second(uart);
 std::atomic<int> ready{0};
 auto open=[&](Ml307Http& http){++ready;while(ready.load()<2)std::this_thread::yield();assert(http.Open("GET","https://test.example/report"));};
 std::thread a(open,std::ref(first)),b(open,std::ref(second));
 a.join();b.join();
 assert(first.GetStatusCode()==200 && second.GetStatusCode()==200);
 first.Close();second.Close();
 std::sort(uart->requested_ids.begin(),uart->requested_ids.end());
 std::sort(uart->deleted_ids.begin(),uart->deleted_ids.end());
 assert((uart->requested_ids==std::vector<int>{0,1}));
 assert((uart->deleted_ids==std::vector<int>{0,1}));
}
void failed_creation(){
 auto uart=std::make_shared<AtUart>();
 Ml307Http first(uart),second(uart);
 uart->fail_create=true;
 assert(!first.Open("GET","https://first.example/report"));
 assert(second.Open("GET","https://second.example/report"));
 assert(second.GetStatusCode()==200);
 first.Close();second.Close();
 assert((uart->deleted_ids==std::vector<int>{0}));
}
int main(){sequential();concurrent();failed_creation();std::cout<<"3 ML307 HTTP creation scenarios passed\n";}
''')
    component = repo / 'components/78__esp-ml307'
    subprocess.run(['c++', '-std=c++17', '-pthread', '-fsanitize=address,undefined',
                    '-fno-omit-frame-pointer', '-I'+str(work),
                    '-I'+str(component/'src/ml307'), '-I'+str(component/'include'),
                    str(work/'test.cc'), str(component/'src/ml307/ml307_http.cc'),
                    '-o', str(work/'test')], check=True)
    subprocess.run([str(work/'test')], check=True)
