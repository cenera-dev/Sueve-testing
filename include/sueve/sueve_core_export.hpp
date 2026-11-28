#ifndef SUEVE_CORE_EXPORT_HPP
#define SUEVE_CORE_EXPORT_HPP

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(SUEVE_BUILDING_DLL)
#define SUEVE_API __declspec(dllexport)
#elif defined(SUEVE_DLL)
#define SUEVE_API __declspec(dllimport)
#endif
#elif (defined(SUEVE_BUILDING_DLL) || defined(SUEVE_DLL)) && defined(__GNUC__)
#define SUEVE_API __attribute__((visibility("default")))
#endif

#ifndef SUEVE_API
#define SUEVE_API
#endif

#endif  // SUEVE_CORE_EXPORT_HPP
