MODEL = 7D
FW_VERSION = 203
TOP_DIR = ../..

AUTOEXEC_BASE = 0x800000
MAIN_FIRMWARE_ADDR = 0xFF010000
PLATFORM_ARCH = armv5te
RESTARTSTART = 0x1F800100
ML_BOOT_OBJ = boot-d45-ch.o

ML_SRC_EXTRA_OBJS = $(addprefix $(BUILD_DIR)/,ml_rpc.o video_hacks.o ptpbuf.o afma.o)

include ../Makefile

.DEFAULT_GOAL := $(BUILD_DIR)/cam_complete
