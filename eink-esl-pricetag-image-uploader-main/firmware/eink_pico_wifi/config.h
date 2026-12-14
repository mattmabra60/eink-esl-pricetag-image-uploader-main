// Public-safe configuration entry point for the Pico W web appliance.
// Network values live in the local, ignored secret.h file.

#pragma once

#include "secret.h"

#ifndef EINK_AP_SSID
#error "Create firmware/eink_pico_wifi/secret.h from secret.example.h"
#endif

