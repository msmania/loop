include ../Makefile.inc

TARGET=gpglobal
TARGET_TEST=$(TARGET)_test
TARGET_LIB=lib$(TARGET).a

LIBS=\

all: $(BIN_DIR)/$(TARGET_LIB) $(BIN_DIR)/$(TARGET_TEST)

$(BIN_DIR)/$(TARGET_TEST): $(TEST_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS) $(LIBS_TEST)

$(BIN_DIR)/$(TARGET_LIB): $(PROD_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	ar -cvq $@ $^

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@[ -d $(OBJ_DIR) ] || mkdir -p $(OBJ_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -o $@ -c $<

clean:
	$(RM) $(ALL_OBJS) $(BIN_DIR)/$(TARGET_TEST) $(BIN_DIR)/$(TARGET_LIB)
