CC=g++
RM=rm -f
SRC_DIR=.
OBJ_DIR=./obj
BIN_DIR=../bin
GTEST_BUILD_DIR=/data/src/googletest/build
GTEST_SRC_DIR=/data/src/googletest
CURLPP_BUILD_DIR=/data/src/curlpp/build
CURLPP_SRC_DIR=/data/src/curlpp

ALL_SRCS=$(wildcard $(SRC_DIR)/*.cpp)
ALL_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(ALL_SRCS:.cpp=.o)))
PROD_SRCS=$(filter-out %_test.cpp, $(ALL_SRCS))
PROD_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(PROD_SRCS:.cpp=.o)))
TEST_SRCS=$(filter-out %main.cpp, $(ALL_SRCS))
TEST_OBJS=$(addprefix $(OBJ_DIR)/, $(notdir $(TEST_SRCS:.cpp=.o)))

INCLUDES=\
	-I$(GTEST_SRC_DIR)/googlemock/include\
	-I$(GTEST_SRC_DIR)/googletest/include\
	-I$(CURLPP_SRC_DIR)/include\

LIBDIRS=\
	-L$(GTEST_BUILD_DIR)/googlemock\
	-L$(GTEST_BUILD_DIR)/googlemock/gtest\
	-L$(CURLPP_BUILD_DIR)\

LIBS_TEST=\
	-lgtest\
	-lgtest_main\
	-lgmock\
	-lpthread\

override CFLAGS+=\
	-Wall\
	-O0\
	-g\
	-fPIC\
	-std=c++14\

override LFLAGS+=\
