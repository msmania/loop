#include <vector>
#include <map>
#include <list>
#include <iostream>
#include <random>
#include <functional>
#include "gp.hpp"
#include "model.hpp"

double gp::cell::update_fitness() {
  const int field_width = 100;
  const int field_height = 100;
  const int initial_energy = 100;
  const int actions_limit = 100;

  field small_world(field_width, field_height);
  small_world.get_ground().pixel(5, 5) = GROUND_FOOD;
  small_world.get_ground().pixel(30, 10) = GROUND_FOOD;
  small_world.get_ground().pixel(10, 20) = GROUND_FOOD;

  life l(small_world, initial_energy, genome());
  l.survive(actions_limit);

  const auto &status = l.get_status();
  return fitness =
    std::max(.0, static_cast<double>(status.energy) / initial_energy);
}
