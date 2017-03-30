#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "body.hpp"

TEST(global, vector) {
  const int N = 10;
  std::vector<int> v(N, 42);
  for (int i = 0; i < N * 6 + 1; ++i) {
    auto it = v.begin();
    circular_shift(v, it, i - N);
    EXPECT_EQ(it - v.begin(), i % N);
  }
}

const std::vector<ground_type> &ground_2d::get_pixels() const {
  return pixels;
}

ground_type &ground_2d::pixel(int x, int y) {
  return pixels[(x + 1) + (y + 1) * (width + 2)];
}

TEST(ground, basic) {
  ground_2d g(1, 3);
  EXPECT_THAT(g.get_pixels(), testing::ElementsAreArray({
    GROUND_WALL, GROUND_WALL, GROUND_WALL,
    GROUND_WALL, GROUND_NONE, GROUND_WALL,
    GROUND_WALL, GROUND_NONE, GROUND_WALL,
    GROUND_WALL, GROUND_NONE, GROUND_WALL,
    GROUND_WALL, GROUND_WALL, GROUND_WALL,
  }));
  EXPECT_EQ(g.get(0, 0), GROUND_NONE);
  EXPECT_EQ(g.get(0, 1), GROUND_NONE);
  EXPECT_EQ(g.get(0, 2), GROUND_NONE);

  field f(3, 1);
  f.get_ground().pixel(2, 0) = GROUND_FOOD;
  EXPECT_THAT(f.get_ground().get_pixels(), testing::ElementsAreArray({
    GROUND_WALL, GROUND_WALL, GROUND_WALL, GROUND_WALL, GROUND_WALL,
    GROUND_WALL, GROUND_NONE, GROUND_NONE, GROUND_FOOD, GROUND_WALL,
    GROUND_WALL, GROUND_WALL, GROUND_WALL, GROUND_WALL, GROUND_WALL,
  }));
}

external_status &field::get_status(life &life) {
  return lives[&life];
}

ground_2d &field::get_ground() {
  return ground;
}

void life::replace_brain(const std::vector<chromosome_type> &new_brain) {
  brain = new_brain;
}

const internal_status &life::get_status() const {
  return status;
}

internal_status &life::get_status() {
  return status;
}

external_status &life::get_external_status() {
  return world.get_status(*this);
}

TEST(life, move_turn) {
  field small_world(5, 4);
  life b(small_world, 0, {{
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE, // hit wall
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
  }});
  const auto &status = small_world.get_status(b);
  const int initial_energy = 100;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 7);
  EXPECT_EQ(status.x, 2);
  EXPECT_EQ(status.y, 3);
  EXPECT_EQ(b.get_status().energy, -1);

  small_world.get_ground().pixel(0, 3) = GROUND_FOOD;
  b.replace_brain({{
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_MOVE,
    ACTION_MOVE, // take food
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
  }});
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 8);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 0);
  EXPECT_EQ(b.get_status().energy, 0);

  b.replace_brain({{ACTION_STOP}});
  EXPECT_EQ(b.survive(initial_energy), initial_energy);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 0);
}

static void check360(life &l,
                     int initial_energy,
                     const std::vector<double> &expected) {
  for (const auto &it : expected) {
    l.survive(initial_energy);
    EXPECT_DOUBLE_EQ(l.get_status().working_memory, it);
  }
}

TEST(life, sensor) {
  field small_world(5, 4);
  life b(small_world, 0, {{
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_SEE,
    ACTION_STOP,
  }});
  const int initial_energy = 100;
  check360(b, initial_energy, {1.0 / 5, 1.0, 1.0, 1.0 / 4});

  b.replace_brain({{
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_SMELL,
    ACTION_STOP,
  }});
  auto &status = small_world.get_status(b);
  status.x = status.y = 1;
  check360(b, initial_energy, {.0, .0, .0, .0});
  small_world.get_ground().pixel(1, 0) = GROUND_FOOD;
  small_world.get_ground().pixel(2, 1) = GROUND_WALL;
  small_world.get_ground().pixel(3, 1) = GROUND_FOOD;
  small_world.get_ground().pixel(1, 3) = GROUND_FOOD;
  check360(b, initial_energy, {.0, 1.0, .0, 1.0 / 2});
}

TEST(life, near_jump_down) {
  field small_world(5, 4);
  life b(small_world, 0, {{
    ACTION_NEAR_JMP_IF_GREATER, static_cast<neuron_type>(8),
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_MOVE,
    ACTION_STOP,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
    ACTION_NEAR_JMP_IF_GREATER, static_cast<neuron_type>(8),
    ACTION_MOVE,
    ACTION_STOP,
  }});
  auto &status = small_world.get_status(b);
  const int initial_energy = 100;

  b.get_status().working_memory = .9;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 5);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 3);

  b.get_status().working_memory = .4;
  status.x = status.y = status.direction = 0;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 3);
  EXPECT_EQ(status.x, 1);
  EXPECT_EQ(status.y, 0);
}

TEST(life, near_jump_up) {
  field small_world(5, 4);
  life b(small_world, 0, {{
    ACTION_NEAR_JMP_IF_LESS, static_cast<neuron_type>(-5),
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
    ACTION_NEAR_JMP_IF_LESS, static_cast<neuron_type>(-4),
    ACTION_STOP,
  }});
  auto &status = small_world.get_status(b);
  const int initial_energy = 100;

  b.get_status().working_memory = .4;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 3);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 1);

  status.x = status.y = status.direction = 0;
  b.get_status().working_memory = .9;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 4);
  EXPECT_EQ(status.x, 2);
  EXPECT_EQ(status.y, 0);
}

TEST(life, far_jump_down) {
  field small_world(5, 4);
  life b(small_world, 0, {{
      ACTION_FAR_JMP_IF_GREATER, static_cast<neuron_type>(2),
      ACTION_FAR_JMP_IF_LESS, static_cast<neuron_type>(4),
      ACTION_STOP,
    }, {
      ACTION_TURN, static_cast<neuron_type>(1),
      ACTION_MOVE,
      ACTION_STOP,
    }, {
      ACTION_STOP,
      ACTION_STOP,
      ACTION_MOVE,
      ACTION_STOP,
    }});
  auto &status = small_world.get_status(b);
  const int initial_energy = 100;

  b.get_status().working_memory = .9;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 2);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 1);

  b.get_status().working_memory = .4;
  status.x = status.y = status.direction = 0;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 4);
  EXPECT_EQ(status.x, 1);
  EXPECT_EQ(status.y, 0);
}

TEST(life, far_jump_up) {
  field small_world(5, 4);
  life b(small_world, 0, {{
      ACTION_FAR_JMP_IF_GREATER, static_cast<neuron_type>(-2),
      ACTION_FAR_JMP_IF_LESS, static_cast<neuron_type>(0),
      ACTION_MOVE,
      ACTION_MOVE,
      ACTION_MOVE,
      ACTION_STOP,
    }, {
      ACTION_STOP,
      ACTION_STOP,
      ACTION_TURN, static_cast<neuron_type>(1),
      ACTION_MOVE,
      ACTION_STOP,
    }, {
      ACTION_STOP,
    }});
  auto &status = small_world.get_status(b);
  const int initial_energy = 100;

  b.get_status().working_memory = .9;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 3);
  EXPECT_EQ(status.x, 1);
  EXPECT_EQ(status.y, 0);

  b.get_status().working_memory = .4;
  status.x = status.y = status.direction = 0;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 5);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 3);
}
