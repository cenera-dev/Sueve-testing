#ifndef SUEVE_CORE_EXPORT_HPP
#define SUEVE_CORE_EXPORT_HPP

#if defined(SUEVE_BUILDING_DLL)
#define SUEVE_API __declspec(dllexport)
#elif defined(SUEVE_DLL)
#define SUEVE_API __declspec(dllimport)
#else
#define SUEVE_API
#endif

#endif  // SUEVE_CORE_EXPORT_HPP
