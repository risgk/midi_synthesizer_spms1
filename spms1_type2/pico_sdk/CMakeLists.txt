# SPMS-1 (type-2) without Arduino: the synth ("spms1/spms1_synth.h") on the Pico SDK alone, with "main.c" on core 0,
# which does what the sketch does: USB MIDI, UART MIDI, and the load on the USB serial
#
#   cmake -S pico_sdk -B build/pico_sdk -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=...
#   cmake --build build/pico_sdk -j
#
# The UF2 file is "build/pico_sdk/spms1_pico_sdk.uf2". The Pico SDK is 2.3.1, with its submodule "lib/tinyusb", and the
# toolchain is GCC 15 (arm-none-eabi). Options:
#   -DSPMS1_PWM_AUDIO=ON       PWM audio in place of I2S
#   -DSPMS1_NO_SAVE=ON         No Save and Clear: the flash is left alone
#   -DSPMS1_TEST_SEQUENCER=ON  A phrase is played beside the MIDI, for a test with no MIDI device
cmake_minimum_required(VERSION 3.13...3.27)

if(NOT PICO_SDK_PATH)
  set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
set(PICO_BOARD pico2 CACHE STRING "Board type")
option(SPMS1_PWM_AUDIO "PWM audio in place of I2S" OFF)
option(SPMS1_TEST_SEQUENCER "A phrase played beside the MIDI" OFF)
option(SPMS1_NO_SAVE "No Save and Clear: the flash is neither read for programs nor written" OFF)

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)
project(spms1_pico_sdk C CXX ASM)
set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)
pico_sdk_init()

if(CMAKE_C_COMPILER_VERSION VERSION_LESS 15)
  message(WARNING "GCC ${CMAKE_C_COMPILER_VERSION}: use GCC 15; the code of an older one may be too slow for the synth")
endif()

# The synth: spms1_synth.cpp, the program Spinel made of the .rb files, and Spinel's runtime. Their code
# that matters for speed asks for -O3 itself, and the rest is made small, as the Arduino build does
set(SPMS1_DIR ${CMAKE_CURRENT_LIST_DIR}/../spms1)
file(GLOB SPMS1_RUNTIME CONFIGURE_DEPENDS ${SPMS1_DIR}/sp_*.c ${SPMS1_DIR}/re_*.c)
set(SPMS1_SOURCES ${SPMS1_DIR}/spms1_synth.cpp ${SPMS1_DIR}/spms1_main.c ${SPMS1_DIR}/unicase.c ${SPMS1_RUNTIME})
set_source_files_properties(${SPMS1_SOURCES} PROPERTIES COMPILE_OPTIONS "-Os;-w")

add_executable(spms1_pico_sdk main.c usb_descriptors.c ${SPMS1_DIR}/spms1_sequencer_c.c ${SPMS1_SOURCES})
target_include_directories(spms1_pico_sdk PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${SPMS1_DIR})
target_compile_definitions(spms1_pico_sdk PRIVATE
  PICO_CORE1_STACK_SIZE=0x1000
  $<$<BOOL:${SPMS1_PWM_AUDIO}>:SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S>
  $<$<BOOL:${SPMS1_NO_SAVE}>:SPMS1_NO_SAVE>
  $<$<BOOL:${SPMS1_TEST_SEQUENCER}>:SPMS1_USE_TEST_SEQUENCER>
)
target_link_libraries(spms1_pico_sdk PRIVATE
  pico_stdlib pico_bootrom pico_multicore pico_unique_id tinyusb_device
  hardware_clocks hardware_dma hardware_flash hardware_pio hardware_pwm hardware_sync hardware_uart
)
pico_enable_stdio_usb(spms1_pico_sdk 0)
pico_enable_stdio_uart(spms1_pico_sdk 0)
pico_add_extra_outputs(spms1_pico_sdk)
