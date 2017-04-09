#include <functional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "global.hpp"

TEST(global, combination) {
  int N = 100;
  int a, b;
  std::set<long> results;
  unsigned int comb = N * (N - 1) / 2;
  for (unsigned int i = 0; i < comb; ++i) {
    combination2(N, (.5 + i) / comb, a, b);
    EXPECT_GE(a, 0);
    EXPECT_LT(a, N);
    EXPECT_GE(b, 0);
    EXPECT_LT(b, N);
    EXPECT_NE(a, b);
    results.insert(static_cast<long>(a) << 32 | b);
  }
  EXPECT_EQ(results.size(), comb);

  double negative_cases[] = {
    -1.0E100, 1.0E100, -1.0E-100
  };
  for (double d : negative_cases) {
    combination2(N, d, a, b);
    EXPECT_EQ(a, 0);
    EXPECT_EQ(b, 0);
  }

  combination2(24320, 0.92264681925656611, a, b);
  combination2(61574, 0.78337647675303224, a, b);
}

TEST(global, circular_shift) {
  const int N = 10;
  std::vector<int> v(N, 42);
  for (int i = 0; i < N * 6 + 1; ++i) {
    auto it = v.begin();
    circular_shift(v, it, i - N);
    EXPECT_EQ(it - v.begin(), i % N);
  }
}

TEST(global, split) {
  std::string a, b;
  EXPECT_EQ(split("", ',', a, b), false);
  EXPECT_EQ(split(",", ',', a, b), false);
  EXPECT_EQ(split("\t\t", ',', a, b), false);
  EXPECT_EQ(split("abcdef", ',', a, b), false);
  EXPECT_EQ(split("abc,", ',', a, b), false);
  EXPECT_EQ(split(",def", ',', a, b), false);

  EXPECT_EQ(split(" 1, 2, 3, 4 ", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "1");
  EXPECT_STREQ(b.c_str(), "2, 3, 4");

  EXPECT_EQ(split(" 1 2 , 3 4 ", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "1 2");
  EXPECT_STREQ(b.c_str(), "3 4");

  EXPECT_EQ(split("a ,b ", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "a");
  EXPECT_STREQ(b.c_str(), "b");

  EXPECT_EQ(split(" a, b", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "a");
  EXPECT_STREQ(b.c_str(), "b");

  EXPECT_EQ(split(" a , b ", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "a");
  EXPECT_STREQ(b.c_str(), "b");

  EXPECT_EQ(split("a,b", ',', a, b), true);
  EXPECT_STREQ(a.c_str(), "a");
  EXPECT_STREQ(b.c_str(), "b");
}

TEST(global, extract_keyvalues) {
  std::stringstream ss(
    "key=value\n"
    "# ratio_generator=0\n"
    "multiple_equal_signs=b=c\n"
    "no_equal_sign\n"
    " space_before_key= nanto\n"
    "space_before_after_equal = iitenki  \n"
    " \t \f \v \n"
    "\n"
    "==\n"
    "=c\n"
    ";   \n"
    "EOF");
  std::vector<std::string> keys;
  std::vector<std::string> values;
  extract_keyvalues(ss, [&](const std::string &key,
                            const std::string &value) {
    keys.push_back(key);
    values.push_back(value);
  });
  EXPECT_THAT(keys, testing::ElementsAre(
    "key",
    "multiple_equal_signs",
    "space_before_key",
    "space_before_after_equal"));
  EXPECT_THAT(values, testing::ElementsAre(
    "value",
    "b=c",
    "nanto",
    "iitenki"));
}
