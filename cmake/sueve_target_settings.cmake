function(sueve_target_compile_options target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8 /EHsc)
    endif()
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
