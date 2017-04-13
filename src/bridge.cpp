#include <vector>
#include <map>
#include <list>
#include <iostream>
#include <random>
#include <functional>
#include <assert.h>
#include "gp.hpp"
#include "model.hpp"

void gp::cell::update_fitness() {
  const int field_width = 8;
  const int field_height = 8;
  const int initial_energy = 100;
  const int actions_limit = 100;
  const int num_foods = 4;
  const int foods[num_foods][2] = {
    {2, 1},
    {1, 4},
    {7, 5},
    {5, 7},
  };
  field small_world(field_width, field_height);
  for (auto it : foods)
    small_world.get_ground().pixel(it[0], it[1]) = GROUND_FOOD;

  life l(small_world, initial_energy, genome());
  l.survive(actions_limit);

  // Difference in fitness is directly related to selection pressure.
  // We want to show significant difference between an individual who
  // found food once and one who found it twice.
  // Please note that zero fitness means immediate death irrespective of
  // selection rate as long as a normal selection dice is used.
  fitness = static_cast<double>(std::max(1, l.get_status().energy - initial_energy)) / num_foods;
  assert(fitness >= .0 && fitness <= 1.0);
}
