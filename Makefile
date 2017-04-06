CC=g++
RM=rm -f
TARGET=t
PROD_TARGET=loop
SRC_DIR=./src
OBJ_DIR=./obj
BIN_DIR=./bin
GTEST_BUILD_DIR=/data/src/googletest/build
GTEST_SRC_DIR=/data/src/googletest

ALL_SRCS=$(wildcard $(SRC_DIR)/*.cpp)
ALL_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(ALL_SRCS:.cpp=.o)))
PROD_SRCS=$(filter-out %_test.cpp, $(ALL_SRCS))
PROD_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(PROD_SRCS:.cpp=.o)))
TEST_SRCS=$(filter-out %main.cpp, $(ALL_SRCS))
TEST_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(TEST_SRCS:.cpp=.o)))

override CFLAGS+=\
	-Wall\
	-O0\
	-g\
	-fPIC\
	-std=c++14\

override LFLAGS+=\

INCLUDES=\
	-I$(GTEST_SRC_DIR)/googlemock/include\
	-I$(GTEST_SRC_DIR)/googletest/include\

LIBDIRS=\
	-L$(GTEST_BUILD_DIR)/googlemock\
	-L$(GTEST_BUILD_DIR)/googlemock/gtest\

LIBS=\
	-lgtest\
	-lgtest_main\
	-lgmock\
	-lpthread\
	-lreadline\

all: default test
default: $(BIN_DIR)/$(PROD_TARGET)
test: $(BIN_DIR)/$(TARGET)

$(BIN_DIR)/$(TARGET): $(TEST_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS)

$(BIN_DIR)/$(PROD_TARGET): $(PROD_OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@[ -d $(OBJ_DIR) ] || mkdir -p $(OBJ_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -o $@ -c $<

clean:
	$(RM) $(ALL_OBJS) $(BIN_DIR)/$(TARGET) $(BIN_DIR)/$(PROD_TARGET)
