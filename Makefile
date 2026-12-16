# ------------------------------------------------
# @author Adrian Szczepanski
# @date 06-03-2022
# ------------------------------------------------

# platform
export PLATFORM := Pc32

# project
export project_name := npos

# sysroot (for cross-compilation)
# export sysroot := 

# Directories
project_dir := .
make_dir := $(project_dir)/make

# Documentation directory
export docs_dir := docs

# External libraries
external_names = \
CppUTest \
littlefs \

external_build_options = \

# Project internal libraries
internal_library_names = \

# Project subprograms
program_names = \
examples/two-contexts \
examples/priorities \
examples/sleep \
examples/message-passing \
examples/filesystem \
examples/blinking-led \
examples/compute-hash \
examples/cli \
examples/mdlwr-cli \

# Project libraries
library_names = \
npos-kernel \
npos-sys \
npos-littlefs \
npos-driver \
npos-driver-emulator \
npos-console \
npos-mdlwr \
npos-usr \

# optimalization flags
# export debug_optimalization := 
# export release_optimalization := 

# Append rest of Makefile from template
include $(make_dir)/Main.mk

# Enter the internal library or program dependencies (by directory name)
# 	E.g.: if libproject-a depends on libproject-b write the line above:
#	libproject-a: libproject-b
npos-sys: npos-kernel
npos-littlefs: npos-kernel npos-sys
npos-driver: npos-kernel npos-sys
npos-driver-emulator: npos-kernel npos-sys npos-driver
npos-console: npos-kernel npos-sys npos-littlefs npos-driver 
npos-mdlwr: npos-kernel npos-sys npos-littlefs npos-driver npos-console 
npos-usr: npos-kernel npos-sys 

# Custom targets
ifeq ($(BUILD), debug)
export custom_cxx_flags += -DNPOS_KERNEL_STATS
endif