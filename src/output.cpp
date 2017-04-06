#include <iomanip>
#include <iostream>
#include <vector>
#include <list>
#include <random>
#include <functional>
#include "gp.hpp"

void gp::chromosome::dump(std::ostream &s) const {
  static const char htoc[] = "0123456789ABCDEF";
  for (auto &c : data) {
    s << htoc[c];
  }
}

void gp::cell::dump(std::ostream &s) const {
  s << id << ','
    << generation << ','
    << std::fixed << std::setw(8) << std::setprecision(6) << fitness << ',';
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (i > 0) s << '|';
    if (chromos[i]) {
      chromos[i]->dump(s);
    }
  }
  s << std::endl;
}

const gp::cell &gp::pool::get_best() const {
  return *champion;
}
