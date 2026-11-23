#ifndef CONFIG_H
#define CONFIG_H 

// The path to Gedas's texel-tuner root directory (parsed by CMakeLists.txt)
#define TEXEL_TUNER_PATH "../../texel-tuner"

#include <cstdint>

#include "VolatileEval.h"

using TuneEval = Volatile::VolatileEval;
constexpr int32_t data_load_thread_count = 4;
constexpr int32_t thread_count = 12;
constexpr static bool print_data_entries = false;
constexpr static int32_t data_load_print_interval = 10000;

#endif // CONFIG_H
