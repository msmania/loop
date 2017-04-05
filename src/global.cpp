#include <cmath>
#include <vector>
#include <assert.h>
#include "global.hpp"

void combination2(unsigned int num_items,
                  double d,
                  int &a,
                  int &b) {
  if (num_items >= 2 && d >= .0 && d < 1.0) {
    int all_comb = num_items * (num_items - 1) / 2;
    long comb_idx = static_cast<long>(d * all_comb) - 1;
    int col = (std::sqrt(9 + 8 * comb_idx) - 3) / 2;
    a = col + 2;
    b = comb_idx - col * (col + 3) / 2;
    assert(a >= 0 && b >= 0);
  }
  else
    a = b = 0;
}
