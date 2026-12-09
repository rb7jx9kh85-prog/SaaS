# FM Radio 3GS — Theos project. iPhone OS 3.0+ / armv7 (iPhone 3GS).
TARGET := iphone:clang:latest:3.0
ARCHS := armv7
INSTALL_TARGET_PROCESSES = FMRadio3GS

include $(THEOS)/makefiles/common.mk

# Flags shared with helper/Makefile.
#  -Werror=unguarded-availability: any API newer than iPhone OS 3.0 is a build error.
#  -nostartfiles + src/crt: modern SDKs no longer ship crt1.o for iOS < 6.
export FM_IOS3_CFLAGS = -fno-objc-arc -fno-stack-protector -fno-modules -std=gnu99 -Wall \
	-Werror=unguarded-availability -Wno-deprecated-declarations -Wno-unused-function \
	-Wno-unknown-warning-option -miphoneos-version-min=3.0 -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0
export FM_IOS3_LDFLAGS = -nostartfiles -miphoneos-version-min=3.0 \
	-Wl,-no_function_starts -Wl,-no_data_in_code_info \
	-Wl,-flat_namespace \
	-Wl,-U,_objc_msgSend_stret -Wl,-U,_objc_msgSendSuper2_stret
# -flat_namespace: the iOS 10.3 SDK records NSArray, NSDate, NSUserDefaults... as exported by
#   CoreFoundation, but on iPhone OS 3 these classes live in Foundation. With the default two-level
#   namespace dyld looks for them in CoreFoundation only and refuses to launch the app ("Symbol not
#   found"): this was the 0.1.0/0.1.1 launch crash. A flat namespace resolves each symbol in whichever
#   loaded image defines it. scripts/fix-dylib-compat.py additionally lowers LC_LOAD_DYLIB
#   compatibility versions (recorded from the 10.3 SDK) so that dyld 3.x never rejects a library.
# objc_msgSend_stret: exported by the iPhone OS 3 libobjc (ARM struct-return ABI) but missing from
# the armv7 section of the SDK's libobjc.tbd; -U binds it at load time by dynamic lookup.

APPLICATION_NAME = FMRadio3GS
FMRadio3GS_FILES = src/main.m src/FMStyle.m src/FMViews.m src/FMTuner.m src/FMControllers.m \
	core/fm_band.c core/rds.c src/crt/ios3_crt.S src/crt/ios3_vars.c
FMRadio3GS_FRAMEWORKS = UIKit Foundation CoreGraphics AudioToolbox MessageUI
FMRadio3GS_CFLAGS = $(FM_IOS3_CFLAGS)
FMRadio3GS_LDFLAGS = $(FM_IOS3_LDFLAGS)
FMRadio3GS_CODESIGN_FLAGS = -S -Hsha1

include $(THEOS_MAKE_PATH)/application.mk

SUBPROJECTS += helper
include $(THEOS_MAKE_PATH)/aggregate.mk
