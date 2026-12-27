# SPMS-1 (type-2) played by a Ruby script on mruby or mruby/c, without R2P2: the gem on the Pico SDK alone, with
# "main.c" on core 0, which runs "script.rb"
#
#   cmake -S . -B build -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=... -DMRBC=/path/to/mrbc
#   cmake --build build -j
#
# The UF2 file is "build/spms1_script.uf2". The Pico SDK is 2.3.1, the toolchain GCC 15 (arm-none-eabi), and mrbc that
# of mruby 4.1.1. Options:
#   -DSPMS1_VM=mruby    mruby 4.1.1 (the default), or
#   -DSPMS1_VM=mrubyc   mruby/c, both as "spms1/src" has them
cmake_minimum_required(VERSION 3.13...3.27)

if(NOT PICO_SDK_PATH)
  set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
set(PICO_BOARD pico2 CACHE STRING "Board type")
set(SPMS1_VM mruby CACHE STRING "mruby or mrubyc")
set(MRBC mrbc CACHE STRING "The compiler of mruby 4.x")

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)
project(spms1_script C CXX ASM)
set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)
pico_sdk_init()

set(GEM_DIR ${CMAKE_CURRENT_LIST_DIR}/../..)
set(VM_DIR ${GEM_DIR}/../spms1/src)

# The class of the gem and the script, in one bytecode
set(SCRIPT_C ${CMAKE_CURRENT_BINARY_DIR}/script.c)
set(SCRIPT_RB ${GEM_DIR}/mrblib/spms1.rb ${CMAKE_CURRENT_LIST_DIR}/script.rb)
add_custom_command(OUTPUT ${SCRIPT_C} COMMAND ${MRBC} -Bscript_bytecode -o ${SCRIPT_C} ${SCRIPT_RB} DEPENDS ${SCRIPT_RB} VERBATIM)

add_executable(spms1_script main.c ${SCRIPT_C} ${GEM_DIR}/src/spms1.c)
if(SPMS1_VM STREQUAL "mruby")
  target_sources(spms1_script PRIVATE ${VM_DIR}/mruby/mruby.c)
  target_include_directories(spms1_script PRIVATE ${VM_DIR}/mruby)
  target_compile_definitions(spms1_script PRIVATE SPMS1_TEST_SEQUENCER_VM=2)  # that "spms1/src/mruby" is built
elseif(SPMS1_VM STREQUAL "mrubyc")
  file(GLOB MRUBYC_SOURCES CONFIGURE_DEPENDS ${VM_DIR}/mrubyc/*.c)
  target_sources(spms1_script PRIVATE ${MRUBYC_SOURCES})
  target_include_directories(spms1_script PRIVATE ${VM_DIR}/mrubyc)
  target_compile_definitions(spms1_script PRIVATE SPMS1_TEST_SEQUENCER_VM=1 SPMS1_MRUBYC)
else()
  message(FATAL_ERROR "SPMS1_VM is mruby or mrubyc")
endif()

# The synth
include(${GEM_DIR}/r2p2.cmake)

target_compile_definitions(spms1_script PRIVATE PICO_STACK_SIZE=0x1000 PICO_CORE1_STACK_SIZE=0x1000)
target_link_libraries(spms1_script PRIVATE
  pico_stdlib pico_multicore
  hardware_clocks hardware_dma hardware_flash hardware_pio hardware_pwm hardware_sync
)
pico_enable_stdio_usb(spms1_script 0)
pico_enable_stdio_uart(spms1_script 0)
pico_add_extra_outputs(spms1_script)
