#pragma once
#include "delta.hpp"
namespace deltaelf {
Identity identify(const char* path);
void     verify(const Identity& expected, int fd);
void     verify(const Identity& expected, const char* path);
Size     verify(const char* patch, const char* file);
} // namespace deltaelf
