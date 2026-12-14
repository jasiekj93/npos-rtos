# ------------------------------------------------
# @author Adrian Szczepanski
# @date 06-03-2023
# ------------------------------------------------

# Target
tested_library_name := npos-driver-emulator

# Directories
project_dir ?= ../..
make_dir := $(project_dir)/make
external_dir := $(project_dir)/external

# Sources 
cxx_sources :=  \
$(wildcard *.cpp) \
$(wildcard */*.cpp) \

# Includes
cxx_includes := \
-I. \
-I$(project_dir)/npos-driver \
-I$(project_dir)/npos-littlefs \
-I$(project_dir)/npos-sys \
-I$(project_dir)/npos-kernel \

# Defines
cxx_defs := \

# Append rest of Makefile from template
include $(make_dir)/SoftwareTestLib.mk