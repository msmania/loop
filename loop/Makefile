include ../Makefile.inc

TARGET=loop
TARGET_TEST=$(TARGET)_test

LIBDIRS+=\
	-L$(BIN_DIR)\

LIBS=\
	-lreadline\
	-ldl\
	-lgpglobal\

all: $(BIN_DIR)/$(TARGET) $(BIN_DIR)/$(TARGET_TEST)

$(BIN_DIR)/$(TARGET): $(PROD_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS)

$(BIN_DIR)/$(TARGET_TEST): $(TEST_OBJS)
		@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
		$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS) $(LIBS_TEST)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@[ -d $(OBJ_DIR) ] || mkdir -p $(OBJ_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -o $@ -c $<

clean:
	$(RM) $(ALL_OBJS) $(BIN_DIR)/$(TARGET) $(BIN_DIR)/$(TARGET_TEST)
