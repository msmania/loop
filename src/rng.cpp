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
