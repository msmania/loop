#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <list>
#include <fstream>
#include "gp.hpp"
#include "model.hpp"

TEST(bridge, basic) {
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

  genome_type genome = {
    {72,68,68,68,67,4,1,-124,2,0,-128,64,-40,10,4,4,55,-16,42,96,3,0,0,19,50,9,5,64,-124,32,0,0,2},
    {16,4,-128,8,0,1,65,20,16,20,17,65,0,0,96}
  };
  life l(small_world, initial_energy, genome);
  l.survive(actions_limit);
  EXPECT_EQ(l.get_status().energy, 100);
}
