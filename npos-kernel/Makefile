# ------------------------------------------------
# @author Adrian Szczepanski
# @date 06-03-2022
# ------------------------------------------------

# Platform
# Uncomment if program platform must be diffrent than the solution
# PLATFORM := Pc32
# Uncomment if program support only specific platforms and otherwise must be skipped
supported_platforms := Pc32 ArmM33

# Target
library_name := npos-kernel

# Directories
project_dir ?= ..
make_dir := $(project_dir)/make
external_dir := $(project_dir)/external

# Sources 
cxx_sources :=  \
$(wildcard libnpos/kernel/*.cpp) \
$(wildcard libnpos/kernel/nps/*.cpp) \
$(wildcard libnpos/kernel/ipc/*.cpp) \
port/$(PLATFORM)/ctxInit.cpp \

# c_sources := \

asm_sources := port/$(PLATFORM)/ctx.s

# Includes
cxx_includes := \
-I. \

# Defines
cxx_defs := \

ifeq ($(BUILD), debug)
cxx_defs += -DNPOS_KERNEL_STATS
endif

# Additional objects
# additional_objects := \

# external libraries
#	e.g. if include flag is '-I$(external_dir)/libFoo'
#	write 'libFoo'
export external_library_include_path = \
etl/include \

# 	for testing purpose - use only PC 32-bit version
export external_library_flags = \

# 	for testing purposes - use only PC 32-bit version
#	e.g. if link flag is '-L$(external_dir)/libFoo/lib'
#	write 'libFoo/lib'
export external_library_paths = \

# Install configuration
installed_include_files = \

installed_include_directories = \

# Uncomment if gcc should be used for compilation *.c files
# use_gcc_for_c_files := 1

# Uncomment if you want to add custom flags for gcc or g++
# custom_c_flags :=
# custom_cxx_flags :=

# Append rest of Makefile from template
include $(make_dir)/SoftwareLib.mk