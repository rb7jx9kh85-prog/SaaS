TARGET := iphone:clang:latest:3.0
ARCHS := armv7

include $(THEOS)/makefiles/common.mk

TOOL_NAME = fmradio-helper
fmradio-helper_FILES = main.c ../core/hci.c ../core/bt_script.c ../core/bcm_fm.c ../src/crt/ios3_crt.S ../src/crt/ios3_vars.c
fmradio-helper_CFLAGS = $(FM_IOS3_CFLAGS)
fmradio-helper_LDFLAGS = $(FM_IOS3_LDFLAGS)
fmradio-helper_FRAMEWORKS = CoreFoundation
fmradio-helper_INSTALL_PATH = /usr/libexec/fmradio3gs
fmradio-helper_CODESIGN_FLAGS = -S -Hsha1

include $(THEOS_MAKE_PATH)/tool.mk
