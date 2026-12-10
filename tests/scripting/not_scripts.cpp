// Test library (US-2.7): a shared library without the scripts entry points.
#if defined(_WIN32)
#define AEGIS_TEST_EXPORT extern "C" __declspec(dllexport)
#else
#define AEGIS_TEST_EXPORT extern "C" __attribute__((visibility("default")))
#endif

AEGIS_TEST_EXPORT int notAScriptsLibrary() {
    return 1;
}
