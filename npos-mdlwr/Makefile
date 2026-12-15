# ------------------------------------------------
# @author Adrian Szczepanski
# @date 06-03-2022
# ------------------------------------------------

# Platform
# Uncomment if program platform must be diffrent than the solution
# PLATFORM := Pc32
# Uncomment if program support only specific platforms and otherwise must be skipped
# supported_platforms := Pc32 Pc64 ArmA7-Linux ArmA9-Linux Rpi64

# Target
library_name := npos-mdlwr

# Directories
project_dir ?= ..
make_dir := $(project_dir)/make
external_dir := $(project_dir)/external

# Sources 
cxx_sources :=  \
$(wildcard libnpos/mdlwr/*.cpp) \
$(wildcard libnpos/mdlwr/dev/*.cpp) \
$(wildcard libnpos/mdlwr/fs/*.cpp) \
$(wildcard libnpos/mdlwr/program/*.cpp) \

# c_sources := \

# asm_sources := \

# Includes
cxx_includes := \
-I. \
-I$(project_dir)/npos-kernel \
-I$(project_dir)/npos-sys \
-I$(project_dir)/npos-console \

# Defines
cxx_defs := \

# Additional objects
# additional_objects := \

# external libraries
#	e.g. if include flag is '-I$(external_dir)/libFoo'
#	write 'libFoo'
export external_library_include_path = \
etl/include \
littlefs/littlefs \

# 	for testing purpose - use only PC 32-bit version
export external_library_flags = \
-lnpos-driver \
-lnpos-littlefs \
-lnpos-sys \
-lnpos-kernel \
-lnpos-console \
-llittlefs \

# 	for testing purposes - use only PC 32-bit version
#	e.g. if link flag is '-L$(external_dir)/libFoo/lib'
#	write 'libFoo/lib'
export external_library_paths = \
littlefs/lib/Pc32/$(BUILD) \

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