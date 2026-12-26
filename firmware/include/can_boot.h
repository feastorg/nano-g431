#pragma once

#include "boot_options.h"

// What the startup code did. NotRun unless built with NANO_G431_CAN_BOOT.
extern boot_options::Status can_boot_status;
