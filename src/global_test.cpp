#include <gtest/gtest.h>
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
