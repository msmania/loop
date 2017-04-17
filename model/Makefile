include ../Makefile.inc

TARGET=gpmodel
TARGET_TEST=$(TARGET)_test
TARGET_SHARED=lib$(TARGET).so

LFLAGS_SHARED=\
	-shared\
	-Wl,-soname,$(TARGET_SHARED)

LIBS=\

all: $(BIN_DIR)/$(TARGET_SHARED) $(BIN_DIR)/$(TARGET_TEST)

$(BIN_DIR)/$(TARGET_SHARED): $(PROD_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS_SHARED) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS)

$(BIN_DIR)/$(TARGET_TEST): $(TEST_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS) $(LIBS_TEST)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@[ -d $(OBJ_DIR) ] || mkdir -p $(OBJ_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -o $@ -c $<

clean:
	$(RM) $(ALL_OBJS) $(BIN_DIR)/$(TARGET_SHARED) $(BIN_DIR)/$(TARGET_TEST)
