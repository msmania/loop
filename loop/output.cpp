#include <iomanip>
#include <iostream>
#include <vector>
#include <list>
#include <random>
#include <functional>
#include <cfloat>
#include "gp.hpp"

void gp::rng_base::dump(std::ostream &s) const {
  s << default_value;
}

void gp::rng_uniform::dump(std::ostream &s) const {
  s << distribution.a() << '-' << distribution.b();
}

void gp::rng_norm::dump(std::ostream &s) const {
  s << distribution.mean() << ',' << distribution.stddev();
}

namespace gp {
  std::ostream& operator<<(std::ostream& s, const gp::rng_base &rng) {
    rng.dump(s);
    return s;
  }
}

void gp::biological_parameters::dump(std::ostream &s) const {
  s
    << "mutation_ratio_per_base = " << *mutation_ratio_per_base << std::endl
    << "deletion_ratio_per_base = " << *deletion_ratio_per_base << std::endl
    << "deletion_range_generator = " << *deletion_range_generator << std::endl
    << "duplication_ratio_per_base = " << *duplication_ratio_per_base << std::endl
    << "duplication_range_generator = " << *duplication_range_generator << std::endl
    << "duplication_repeatcount_generator = " << *duplication_repeatcount_generator << std::endl
    << "inversion_ratio_per_base = " << *inversion_ratio_per_base << std::endl
    << "inversion_range_generator = " << *inversion_range_generator << std::endl
    << "single_crossover_ratio_per_base = " << *single_crossover_ratio_per_base << std::endl
    << "double_crossover_ratio_per_base = " << *double_crossover_ratio_per_base << std::endl
    << "crossover_range_generator = " << *crossover_range_generator << std::endl
    << "coupling_rates_per_generation = " << *coupling_rates_per_generation << std::endl
    << "selection_rates_per_generation = " << selection_rates_per_generation << std::endl
    << "fitness_error_margin = " << fitness_error_margin << std::endl
    ;
}

const std::list<gplog::record*> &gp::chromosome::get_history() const {
  return mutation_records;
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

void gp::cell::dump_history(std::ostream &s, const char *prefix) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    std::string prefix_str = std::string(prefix) + std::to_string(i) + ',';
    for (auto it : chromos[i]->get_history()) {
      s << prefix_str;
      it->dump(s);
      s << std::endl;
    }
  }
}

const gp::cell &gp::pool::get_champion() const {
  return *champion;
}

void gp::pool::dump(std::ostream &s) const {
  for (size_t i = 0; i < cells.size(); ++i) {
    if (cells[i]) {
      cells[i]->dump(s);
    }
  }
}

void gp::pool::dump_history(std::ostream &s) const {
  for (size_t i = 0; i < cells.size(); ++i) {
    if (cells[i]) {
      std::string prefix = std::to_string(cells[i]->get_id()) + ',';
      cells[i]->dump_history(s, prefix.c_str());
    }
  }
}

void gp::pool::dump_stat(std::ostream &s) const {
  std::vector<std::pair<int, int> > chromo_sizes;
  double fitness_total, fitness_min, fitness_max, chromos_total;
  fitness_total = fitness_max = chromos_total = 0;
  fitness_min = DBL_MAX;

  for (auto it : cells) {
    double fitness = it->get_fitness();
    fitness_total += fitness;
    fitness_min = std::min(fitness_min, fitness);
    fitness_max = std::max(fitness_max, fitness);
    chromos_total += it->get_num_chromosomes();
    it->collect_stat(chromo_sizes);
  }

  s << "N = " << cells.size() << std::endl
    << "Fitness = Min:" << fitness_min
    << " Max:" << fitness_max
    << " Avg:" << fitness_total / cells.size() << std::endl
    << "Avg. # of Chromos = " << std::setprecision(2)
    << 0.01 * std::floor(100.0 * chromos_total / cells.size()) << std::endl
    << "Avg. Chromosome length =";
  const size_t n = std::min(static_cast<size_t>(5u), chromo_sizes.size());
  for (size_t i = 0; i < n; ++i) {
    auto &item = chromo_sizes[i];
    s << ' ' << std::setprecision(3)
      << static_cast<double>(item.first) / item.second;
  }
  if (chromo_sizes.size() > 5)
    s << " ...";
  s << std::endl;
}
