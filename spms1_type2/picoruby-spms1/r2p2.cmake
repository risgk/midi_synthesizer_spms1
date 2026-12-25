# The synth built into R2P2: included at the end of mrbgems/picoruby-r2p2/cmake/CMakeLists.txt (install.rb adds the line)
#
# SPMS1_PWM_AUDIO=1 in the environment for PWM audio in place of I2S
if(NOT PICO_PLATFORM MATCHES "^rp2350")
  message(FATAL_ERROR "picoruby-spms1 needs an RP2350 (Pico 2 or Pico 2 W)")
endif()
if(CMAKE_C_COMPILER_VERSION VERSION_LESS 15)
  message(WARNING "GCC ${CMAKE_C_COMPILER_VERSION}: use GCC 15; the code of an older one may be too slow for SPMS-1")
endif()

set(SPMS1_DIR ${CMAKE_CURRENT_LIST_DIR}/../spms1)
file(GLOB SPMS1_RUNTIME CONFIGURE_DEPENDS ${SPMS1_DIR}/sp_*.c ${SPMS1_DIR}/re_*.c)
set(SPMS1_SOURCES ${SPMS1_DIR}/spms1_synth.cpp ${SPMS1_DIR}/spms1_main.c ${SPMS1_DIR}/unicase.c ${SPMS1_RUNTIME})
# Their code that matters for speed asks for -O3 itself, and the rest is made small
set_source_files_properties(${SPMS1_SOURCES} PROPERTIES COMPILE_OPTIONS "-Os;-w")
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/spms1_flash.c PROPERTIES INCLUDE_DIRECTORIES ${SPMS1_DIR})

# No Save: the end of the flash is R2P2's file system
set(SPMS1_DEFINITIONS SPMS1_NO_SAVE)
if("$ENV{SPMS1_PWM_AUDIO}")
  list(APPEND SPMS1_DEFINITIONS SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
endif()
set_source_files_properties(${SPMS1_DIR}/spms1_synth.cpp PROPERTIES COMPILE_DEFINITIONS "${SPMS1_DEFINITIONS}")

target_sources(${PROJECT_NAME} PRIVATE ${SPMS1_SOURCES} ${CMAKE_CURRENT_LIST_DIR}/spms1_flash.c)
target_link_options(${PROJECT_NAME} PRIVATE -Wl,--wrap=flash_range_erase -Wl,--wrap=flash_range_program)
