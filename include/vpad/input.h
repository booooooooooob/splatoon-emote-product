#pragma once

#include <cstdint>

#define WUPS_PLUGIN_NAME(name)
#define WUPS_PLUGIN_VERSION(ver)
#define WUPS_PLUGIN_AUTHOR(author)
#define WUPS_PLUGIN_LICENSE(lic)

#define DECL_FUNCTION(res, name, ...) \
    using name##_t = res (*)(__VA_ARGS__); \
    static res my_##name(__VA_ARGS__); \
    static name##_t real_##name = nullptr

#define WUPS_MUST_REPLACE(func, replacement, original) \
    do { (void)(func); (void)(replacement); (void)(original); } while (0)

#define INITIALIZE_PLUGIN() static void _wups_init_plugin()
#define DEINITIALIZE_PLUGIN() static void _wups_deinit_plugin()
