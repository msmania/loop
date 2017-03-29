#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "body.hpp"

TEST(global, vector) {
  std::vector<int> a = {1,2,3,4,5};
  auto it = a.begin() - 100;
  EXPECT_EQ(*(std::max(it, a.begin())), 1);
  it = a.end() + 100;
  EXPECT_EQ(*(std::min(it, a.end() - 1)), 5);
}

const std::vector<ground_type> &ground_2d::get_pixels() const {
  return pixels;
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
}

const external_status &field::get_status(life &life) {
  return lives[&life];
}

void life::replace_brain(const std::vector<neuron_type> &new_brain) {
  brain = new_brain;
}

const internal_status &life::get_status() const {
  return status;
}

internal_status &life::get_status() {
  return status;
}

TEST(life, move_turn) {
  field small_world(5, 4);
  life b(small_world, {
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE, // hit wall
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
  });
  const auto &status = small_world.get_status(b);
  const int initial_energy = 100;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 7);
  EXPECT_EQ(status.x, 2);
  EXPECT_EQ(status.y, 3);

  b.replace_brain({
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_TURN, static_cast<neuron_type>(-1),
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_MOVE,
    ACTION_STOP,
  });
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 8);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 0);

  b.replace_brain({ACTION_STOP});
  EXPECT_EQ(b.survive(initial_energy), initial_energy);
  EXPECT_EQ(status.x, 0);
  EXPECT_EQ(status.y, 0);
}

TEST(life, sensor) {
  field small_world(5, 4);
  life b(small_world, {
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_SENSE,
    ACTION_STOP,
  });
  const auto &status = b.get_status();
  const int initial_energy = 100;
  b.survive(initial_energy);
  EXPECT_DOUBLE_EQ(status.working_memory, 1.0 / 5);
  b.survive(initial_energy);
  EXPECT_DOUBLE_EQ(status.working_memory, 1.0);
  b.survive(initial_energy);
  EXPECT_DOUBLE_EQ(status.working_memory, 1.0);
  b.survive(initial_energy);
  EXPECT_DOUBLE_EQ(status.working_memory, 1.0 / 4);
}

TEST(life, jump_if) {
  field small_world(5, 4);
  life b(small_world, {
    ACTION_NEAR_JMP_IF_GREATER, static_cast<neuron_type>(3),
    ACTION_TURN, static_cast<neuron_type>(1),
    ACTION_MOVE,
    ACTION_STOP,
    ACTION_MOVE,
    ACTION_STOP,
  });
  const auto &status = small_world.get_status(b);
  const int initial_energy = 100;

  b.get_status().working_memory = .9;
  EXPECT_EQ(b.survive(initial_energy), initial_energy - 3);
  EXPECT_EQ(status.x, 1);
  EXPECT_EQ(status.y, 0);

//  b.get_status().working_memory = .4;
//  EXPECT_EQ(b.survive(initial_energy), initial_energy - 2);
//  EXPECT_EQ(status.x, 0);
//  EXPECT_EQ(status.y, 1);
}
