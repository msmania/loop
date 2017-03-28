#include <random>
#include "loop.hpp"

template <class T>
gp::rng_base<T>::rng_base(T def) : default_value(def) {}

template <class T>
T gp::rng_base<T>::next() {
  return default_value;
}

gp::rng_real::rng_real(unsigned int seed)
  : rng_base(.0), generator(seed), distribution() {}

double gp::rng_real::next() {
  return distribution(generator);
}

gp::rng_int_norm::rng_int_norm(unsigned int seed, double mean, double sd)
  : rng_base(0), generator(seed), distribution(mean, sd) {}

int gp::rng_int_norm::next() {
  return distribution(generator);
}

// These static variables need to be defined here; otherwise link fails
gp::rng_base<double> gp::biological_parameters::static_ratio_generator(.0);
gp::rng_base<int> gp::biological_parameters::static_int_generator(0);
