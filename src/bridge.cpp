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
  const int num_foods = 3;
  const int foods[num_foods][2] = {
    {2, 1},
    {1, 4},
    {7, 5},
  };
  field small_world(field_width, field_height);
  for (auto it : foods)
    small_world.get_ground().pixel(it[0], it[1]) = GROUND_FOOD;

  life l(small_world, initial_energy, genome());
  l.survive(actions_limit);

  // Difference in fitness is directly related to selection pressure.
  // We want to show significant difference between an individual who
  // found food onve and one who found it twice.  Moreover, zero fitness
  // means immediate death.  To avoid it, +1 to both the numerator and
  // the denominator.
  fitness = std::max(.0, static_cast<double>(l.get_status().energy - initial_energy + 1)
                                          / (num_foods + 1));
  assert(fitness >= .0 && fitness <= 1.0);
}
