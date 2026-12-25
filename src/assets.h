// Files compiled into the program.
#pragma once
#define ASSET(n) extern "C" const unsigned char n[], n##_end[];
ASSET(a_front) ASSET(a_left) ASSET(a_right) ASSET(a_up) ASSET(a_down) ASSET(a_back) ASSET(a_gun) ASSET(a_txt) ASSET(a_bold) ASSET(a_big) ASSET(a_huge) ASSET(a_icon)
#undef ASSET
