CC=g++
RM=rm -f
TARGET=t
SRC_DIR=./src
OBJ_DIR=./obj
BIN_DIR=./bin
GTEST_BUILD_DIR=/data/src/googletest/build
GTEST_SRC_DIR=/data/src/googletest

ALL_SRCS=$(wildcard $(SRC_DIR)/*.cpp)
SRCS=$(ALL_SRCS)
#SRCS=$(filter-out %_test.cpp, $(ALL_SRCS))
OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(SRCS:.cpp=.o)))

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

default: $(BIN_DIR)/$(TARGET)

$(BIN_DIR)/$(TARGET): $(OBJS)
	@[ -d $(BIN_DIR) ] || mkdir -p $(BIN_DIR)
	$(CC) $(LFLAGS) $(LIBDIRS) $^ -o $@ $(LIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@[ -d $(OBJ_DIR) ] || mkdir -p $(OBJ_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -o $@ -c $<

clean:
	$(RM) $(OBJS) $(BIN_DIR)/$(TARGET)
