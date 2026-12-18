MODULE_NAME = filmlab
MODULE_OBJS = $(BUILD_DIR)/filmlab.o $(BUILD_DIR)/decode.o \
              $(BUILD_DIR)/display.o $(BUILD_DIR)/film.o \
              $(BUILD_DIR)/jpeg.o $(BUILD_DIR)/save.o
TOP_DIR = ../..

include $(TOP_DIR)/modules/Makefile
.DEFAULT_GOAL := $(BUILD_DIR)/module_complete

# The 7D has no hardware divide. Optimize the pixel/entropy loops for
# speed without changing optimization of the firmware or other modules.
$(BUILD_DIR)/film.o $(BUILD_DIR)/jpeg.o $(BUILD_DIR)/decode.o \
    $(BUILD_DIR)/display.o: CFLAGS += -O2

$(BUILD_DIR)/film.o: engine/film.c engine/film.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(CDEPS_FLAGS) -c -o $@ $<
