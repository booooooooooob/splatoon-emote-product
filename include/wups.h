#pragma once

#include <cstdint>

#define WUPS_PLUGIN_NAME(name)
#define WUPS_PLUGIN_VERSION(ver)
#define WUPS_PLUGIN_AUTHOR(author)
#define WUPS_PLUGIN_LICENSE(lic)
#define WUPS_PLUGIN_DESCRIPTION(desc)

#define WUPS_LOADER_LIBRARY_VPAD 0

#define DECL_FUNCTION(res, name, ...) \
    using name##_t = res (*)(__VA_ARGS__); \
    static name##_t real_##name = nullptr; \
    static res my_##name(__VA_ARGS__)

#define _WUPS_CONCAT_IMPL(a, b) a##b
#define _WUPS_CONCAT(a, b) _WUPS_CONCAT_IMPL(a, b)

#define WUPS_MUST_REPLACE(func, lib, target) \
    static const int _WUPS_CONCAT(_wups_replace_guard_, __LINE__) = \
        ((void)(func), (void)(lib), (void)(target), 0)

#define INITIALIZE_PLUGIN() static void _wups_init_plugin()
#define DEINITIALIZE_PLUGIN() static void _wups_deinit_plugin()
#define ON_APPLICATION_START() static void _wups_on_app_start()
#define ON_APPLICATION_ENDS() static void _wups_on_app_ends()
