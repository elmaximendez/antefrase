NAME = Antefrase
DPF_PATH ?= ../DPF
FILES_DSP = PluginAntefrase.cpp Licencia.cpp
FILES_UI = UIAntefrase.cpp Archivos.cpp
UI_TYPE = opengl
include $(DPF_PATH)/Makefile.plugins.mk
BUILD_CXX_FLAGS += -std=c++17
ifeq ($(WINDOWS),true)
LINK_FLAGS += -lole32 -lshell32 -luuid -lcomdlg32 -lwinhttp -ladvapi32
endif
TARGETS = vst3
all: $(TARGETS)
