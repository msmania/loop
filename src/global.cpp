#include <iostream>
#include <cmath>
#include <vector>
#include <functional>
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

void extract_keyvalues(std::istream &s,
  const std::function<void(const std::string &,
                           const std::string &)> &callback) {
  const char whitespaces[] = " \f\t\v\n\r";
  std::string line;
  while (std::getline(s, line)) {
    // Skip blank or commented line
    if (line.empty()
        || line.find_first_not_of(whitespaces) == std::string::npos
        || std::string("#;").find(line[0]) != std::string::npos)
      continue;

    auto equal_sign = line.find('=');
    if (equal_sign == std::string::npos) continue;
    auto key = line.substr(0, equal_sign);
    key.erase(key.find_last_not_of(whitespaces) + 1);
    if (key.empty()) continue;

    equal_sign = line.find_first_not_of(whitespaces, equal_sign + 1);
    auto value = line.substr(equal_sign,
                          line.find_last_not_of(whitespaces) + 1 - equal_sign);
    callback(key, value);
  }
}
