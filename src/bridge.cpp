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
  const int field_width = 10;
  const int field_height = 10;
  const int initial_energy = 100;
  const int actions_limit = 100;
  const int num_foods = 3;
  const int foods[num_foods][2] = {
    {2, 2},
    {8, 1},
    {3, 7},
  };
  field small_world(field_width, field_height);
  for (auto it : foods)
    small_world.get_ground().pixel(it[0], it[1]) = GROUND_FOOD;

  life l(small_world, initial_energy, genome());
  l.survive(actions_limit);

  fitness = std::max(.0,
                     static_cast<double>(l.get_status().energy)
                       / (initial_energy + num_foods));
  assert(fitness >= .0 && fitness <= 1.0);
}
