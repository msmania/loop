#include <random>
#include "loop.hpp"

double gp::rng::next() {
  return .0;
}

gp::rng_manual::rng_manual(double def) : default_value(def) {
}

void gp::rng_manual::set_default(double new_value) {
  default_value = new_value;
}

double gp::rng_manual::next() {
  return default_value;
}

gp::rng_normal::rng_normal()
  : distribution(0, 1) {}

double gp::rng_normal::next() {
  return distribution(generator);
}
