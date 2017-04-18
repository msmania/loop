#include <iostream>
#include <random>
#include <map>
#include <functional>
#include <assert.h>
#include "../shared/global.hpp"
#include "config.hpp"

gp::rng_base::rng_base(double def) : default_value(def) {}

double gp::rng_base::next() {
  return default_value;
}

void gp::rng_base::dump(std::ostream &s) const {
  s << default_value;
}

gp::rng_uniform::rng_uniform()
  : rng_base(.0), generator(), distribution() {}

gp::rng_uniform::rng_uniform(unsigned int seed)
  : rng_base(.0), generator(seed), distribution(0.0, 1.0) {}

void gp::rng_uniform::reset(unsigned int seed) {
  generator.seed(seed);
}

double gp::rng_uniform::next() {
  return distribution(generator);
}

void gp::rng_uniform::dump(std::ostream &s) const {
  s << distribution.a() << '-' << distribution.b();
}

gp::rng_norm::rng_norm()
  : rng_base(.0), generator(), distribution() {}

gp::rng_norm::rng_norm(unsigned int seed, double mean, double sd)
  : rng_base(.0), generator(seed), distribution(mean, sd) {}

void gp::rng_norm::reset(unsigned int seed, double mean, double sd) {
  generator.seed(seed);
  distribution.param(std::normal_distribution<double>::param_type(mean, sd));
}

double gp::rng_norm::next() {
  return distribution(generator);
}

void gp::rng_norm::dump(std::ostream &s) const {
  s << distribution.mean() << ',' << distribution.stddev();
}

gp::rng_base gp::biological_parameters::static_generator(.0);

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

gp::configuration_set::configuration_set()
  : biological_parameters(),
    plugin_path(),
    plugin_entrypoint(),
    initial_chromosomes(0),
    initial_chromosome_size(0) {
  ratio_generator = natural_selection_dice = &uniform_dist;
  mutation_ratio_per_base = &bitswap_ratio_dist;
  deletion_ratio_per_base = &deletion_ratio_dist;
  duplication_ratio_per_base = &duplication_ratio_dist;
  inversion_ratio_per_base = &inversion_ratio_dist;
  single_crossover_ratio_per_base = &sco_ratio_dist;
  double_crossover_ratio_per_base = &dco_ratio_dist;
  coupling_rates_per_generation = &coupling_ratio_dist;
  deletion_range_generator = &deletion_range_dist;
  duplication_range_generator = &duplication_range_dist;
  duplication_repeatcount_generator = &duplication_repeatcount_dist;
  inversion_range_generator = &inversion_range_dist;
  crossover_range_generator = &crossover_range_dist;
}

void gp::configuration_set::load(std::istream &s) {
  struct parameter_value {
    enum {SEED, DOUBLE, RNG, STRING, INT} type;
    union general_field {
      rng_norm configuration_set::*field_rng;
      double configuration_set::*field_double;
      std::string configuration_set::*field_string;
      int configuration_set::*field_integer;

      // G++ does not handle C99's designated initializer in a nested
      // structure, throwing internal compiler error in reshape_init_class.
      // To workaround that, define the ctors to initialize the inner union.
      // http://stackoverflow.com/questions/21579206/is-this-a-gcc-bug-initializing-structs-with-unions
      // https://gcc.gnu.org/bugzilla/show_bug.cgi?id=59832
      general_field() {}
      general_field(rng_norm configuration_set::*f) : field_rng(f) {}
      general_field(double configuration_set::*f) : field_double(f) {}
      general_field(std::string configuration_set::*f) : field_string(f) {}
      general_field(int configuration_set::*f) : field_integer(f) {}
    } u;
    std::string value;
  };

  static std::map<std::string, parameter_value> defined_parameters = {
    {"seed", {parameter_value::SEED}},
    {"selection_rates_per_generation", {parameter_value::DOUBLE, {&configuration_set::selection_rates_per_generation}}},
    {"fitness_error_margin", {parameter_value::DOUBLE, {&configuration_set::fitness_error_margin}}},
    {"coupling_rates_per_generation", {parameter_value::RNG, {&configuration_set::coupling_ratio_dist}}},
    {"mutation_ratio_per_base", {parameter_value::RNG, {&configuration_set::bitswap_ratio_dist}}},
    {"deletion_ratio_per_base", {parameter_value::RNG, {&configuration_set::deletion_ratio_dist}}},
    {"deletion_range_generator", {parameter_value::RNG, {&configuration_set::deletion_range_dist}}},
    {"duplication_ratio_per_base", {parameter_value::RNG, {&configuration_set::duplication_ratio_dist}}},
    {"duplication_range_generator", {parameter_value::RNG, {&configuration_set::duplication_range_dist}}},
    {"duplication_repeatcount_generator", {parameter_value::RNG, {&configuration_set::duplication_repeatcount_dist}}},
    {"inversion_ratio_per_base", {parameter_value::RNG, {&configuration_set::inversion_ratio_dist}}},
    {"inversion_range_generator", {parameter_value::RNG, {&configuration_set::inversion_range_dist}}},
    {"single_crossover_ratio_per_base", {parameter_value::RNG, {&configuration_set::sco_ratio_dist}}},
    {"double_crossover_ratio_per_base", {parameter_value::RNG, {&configuration_set::dco_ratio_dist}}},
    {"crossover_range_generator", {parameter_value::RNG, {&configuration_set::crossover_range_dist}}},
    {"plugin_path", {parameter_value::STRING, {&configuration_set::plugin_path}}},
    {"plugin_entrypoint", {parameter_value::STRING, {&configuration_set::plugin_entrypoint}}},
    {"initial_chromosomes", {parameter_value::INT, {&configuration_set::initial_chromosomes}}},
    {"initial_chromosome_size", {parameter_value::INT, {&configuration_set::initial_chromosome_size}}},
  };

  for (auto it : defined_parameters)
    it.second.value = "";

  extract_keyvalues(s, [&](const std::string &key,
                           const std::string &value) {
    auto found = defined_parameters.find(key);
    if (found != defined_parameters.end())
      found->second.value = value;
  });
  int seed;
  try {
    seed = std::stoi(defined_parameters["seed"].value);
  }
  catch (std::exception e) {
    seed = 0;
  }

  uniform_dist.reset(seed);

  std::string a, b;
  double d1, d2;
  int n;
  for (auto it : defined_parameters) {
    switch (it.second.type) {
    case parameter_value::SEED:
      // Seed should have been loaded before the loop.  Skip.
      break;
    case parameter_value::RNG:
      if (split(it.second.value, ',', a, b)) {
        try {
          d1 = std::stod(a);
          d2 = std::stod(b);
        }
        catch (std::exception e) {
          d1 = d2 = .0;
        }
        (this->*(it.second.u.field_rng)).reset(seed, d1, d2);
      }
      break;
    case parameter_value::DOUBLE:
      try {
        d1 = std::stod(it.second.value);
      }
      catch (std::exception e) {
        d1 = .0;
      }
      (this->*(it.second.u.field_double)) = d1;
      break;
    case parameter_value::STRING:
      (this->*(it.second.u.field_string)) = it.second.value;
      break;
    case parameter_value::INT:
      try {
        n = std::stoi(it.second.value);
      }
      catch (std::exception e) {
        n = 0;
      }
      (this->*(it.second.u.field_integer)) = n;
      break;
    default:
      assert(false);
      break;
    }
  }
}

void gp::configuration_set::dump(std::ostream &s) const {
  biological_parameters::dump(s);
  s << "plugin_path = " << plugin_path << std::endl
    << "plugin_entrypoint = " << plugin_entrypoint << std::endl
    << "initial_chromosomes = " << initial_chromosomes << std::endl
    << "initial_chromosome_size = " << initial_chromosome_size << std::endl
    ;
}
