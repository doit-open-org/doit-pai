#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#ifndef __has_include
#define __has_include(x) 0
#endif

#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif

#if !defined(ESP_PLATFORM) && !defined(CONFIG_APP_ENABLE_GAMES)
#define CONFIG_APP_ENABLE_GAMES 1
#endif

#endif
