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
    b = comb_idx - static_cast<long>(col) * (col + 3) / 2;
    assert(a >= 0 && b >= 0);
  }
  else
    a = b = 0;
}

bool split(const std::string &line,
           char c,
           std::string &a,
           std::string &b) {
  a = b = "";
  if (line.empty()) return false;

  const char whitespaces[] = " \f\t\v\n\r";
  auto begin = line.find_first_not_of(whitespaces);
  if (begin == std::string::npos) return false;

  auto comma = line.find(c);
  if (comma == std::string::npos || comma == begin) return false;

  auto end = line.find_last_not_of(whitespaces, comma - 1);
  a = line.substr(begin, end - begin + 1);

  begin = line.find_first_not_of(whitespaces, comma + 1);
  if (begin == std::string::npos) return false;

  end = line.find_last_not_of(whitespaces);
  b = line.substr(begin, end - begin + 1);

  return true;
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

    std::string key, value;
    if (split(line, '=', key, value)) {
      callback(key, value);
    }
  }
}
