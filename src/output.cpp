#include <iomanip>
#include <iostream>
#include <vector>
#include <list>
#include <random>
#include <functional>
#include "gp.hpp"

void gp::rng_real_uniform::dump(std::ostream &s) const {
  s << distribution.a() << '-' << distribution.b();
}

void gp::rng_real_norm::dump(std::ostream &s) const {
  s << distribution.mean() << ',' << distribution.stddev();
}

void gp::rng_int_norm::dump(std::ostream &s) const {
  generator.dump(s);
}

template<class T>
std::ostream& gp::operator<<(std::ostream& s, const gp::rng_base<T>& rng) {
  rng.dump(s);
  return s;
}

void gp::biological_parameters::dump(std::ostream &s) const {
  s << "ratio_generator=" << *ratio_generator << std::endl
    << "mutation_ratio_per_base=" << *mutation_ratio_per_base << std::endl
    << "deletion_ratio_per_base=" << *deletion_ratio_per_base << std::endl
    << "duplication_ratio_per_base=" << *duplication_ratio_per_base << std::endl
    << "inversion_ratio_per_base=" << *inversion_ratio_per_base << std::endl
    << "single_crossover_ratio_per_base=" << *single_crossover_ratio_per_base << std::endl
    << "double_crossover_ratio_per_base=" << *double_crossover_ratio_per_base << std::endl
    << "coupling_rates_per_generation=" << *coupling_rates_per_generation << std::endl
    << "natural_selection_dice=" << *natural_selection_dice << std::endl
    << "deletion_range_generator=" << *deletion_range_generator << std::endl
    << "duplication_range_generator=" << *duplication_range_generator << std::endl
    << "duplication_repeatcount_generator=" << *duplication_repeatcount_generator << std::endl
    << "inversion_range_generator=" << *inversion_range_generator << std::endl
    << "crossover_range_generator=" << *crossover_range_generator << std::endl
    << "selection_rates_per_generation=" << selection_rates_per_generation << std::endl
    << "fitness_error_margin=" << fitness_error_margin << std::endl;
}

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
