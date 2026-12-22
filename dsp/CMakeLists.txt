file(GLOB_RECURSE MOD8_DSP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)

add_library(mod8_dsp STATIC ${MOD8_DSP_SOURCES})
target_include_directories(mod8_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(mod8_dsp PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(mod8_dsp PRIVATE /W4 /permissive-)
else()
    target_compile_options(mod8_dsp PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()
set_target_properties(mod8_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON) # linked into the VST3 shared module
