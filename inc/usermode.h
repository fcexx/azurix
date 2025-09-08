#pragma once
#include <stdint.h>

// Switch to ring3 at entry with user stack pointer
void enter_usermode(uint64_t entry, uint64_t user_sp);


