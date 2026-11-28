function(sueve_target_compile_options target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8)
        if(SUEVE_EXCEPTIONS)
            target_compile_options(${target} PRIVATE /EHsc /GR)
        else()
            target_compile_options(${target} PRIVATE /EHs-c- /GR-)
            target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0)
        endif()
    elseif(SUEVE_EXCEPTIONS)
        target_compile_options(${target} PRIVATE -fexceptions -frtti)
    else()
        target_compile_options(${target} PRIVATE -fno-exceptions -fno-rtti)
    endif()
endfunction()

# The MSVC standard library selects its code with _HAS_EXCEPTIONS, so every
# project that links sueve must see the same value as sueve itself.
function(sueve_target_exception_usage target)
    if(MSVC AND NOT SUEVE_EXCEPTIONS)
        target_compile_definitions(${target} INTERFACE _HAS_EXCEPTIONS=0)
    endif()
endfunction()

# SUEVE_EXCEPTIONS alone selects the exception and RTTI flags. Flags from the
# CMake defaults or a parent project would conflict with it (MSVC D9025).
# The change stays in the scope of the caller, so a parent project keeps its
# own flags. Call it before the first target, which copies COMPILE_OPTIONS.
function(sueve_remove_inherited_exception_flags)
    set(exception_flag "[/-]EH[a-z-]*|[/-]GR-?|-f(no-)?(exceptions|rtti)")

    get_directory_property(options COMPILE_OPTIONS)
    list(FILTER options EXCLUDE REGEX "^(${exception_flag})$")
    set_directory_properties(PROPERTIES COMPILE_OPTIONS "${options}")

    set(flag_vars CMAKE_CXX_FLAGS)
    foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES CMAKE_BUILD_TYPE)
        string(TOUPPER "${config}" config)
        list(APPEND flag_vars CMAKE_CXX_FLAGS_${config})
    endforeach()
    set(exception_token "(^|[ \t])(${exception_flag})([ \t]|$)")
    foreach(flag_var IN LISTS flag_vars)
        set(flags "${${flag_var}}")
        set(previous_flags "")
        # Adjacent flags share one separator, so one pass can miss every second flag.
        while(NOT flags STREQUAL previous_flags)
            set(previous_flags "${flags}")
            string(REGEX REPLACE "${exception_token}" "\\1" flags "${flags}")
        endwhile()
        string(STRIP "${flags}" flags)
        set(${flag_var} "${flags}" PARENT_SCOPE)
    endforeach()
endfunction()

# DEFINE_SYMBOL applies only to the shared library itself, but the module
# object libraries compile the library code, so each one defines the symbol.
# Hidden visibility makes every platform export only SUEVE_API symbols, as
# Windows does, so a missing SUEVE_API fails on every platform.
function(sueve_target_library_code target)
    if(NOT SUEVE_BUILD_SHARED)
        return()
    endif()
    set_target_properties(${target} PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        POSITION_INDEPENDENT_CODE ON)
    target_compile_definitions(${target} PRIVATE SUEVE_DLL SUEVE_BUILDING_DLL)
endfunction()
