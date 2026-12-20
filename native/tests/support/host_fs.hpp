#pragma once
#include <sys/stat.h>
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
