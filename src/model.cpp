#include <iostream>
#include <vector>
#include <map>
#include <cmath>
#include <functional>
#include <assert.h>
#include "global.hpp"
#include "model.hpp"

ground_2d::ground_2d(int width, int height)
  : pixels((width + 2) * (height + 2), GROUND_NONE), width(width) {
  for (int i = 0; i < width + 1; ++i)
    pixels[i] = pixels[pixels.size() - 1 - i] = GROUND_WALL;
  for (int i = 0; i < height + 1; ++i)
    pixels[width + 1 + (width + 2) * i]
      = pixels[(width + 2) * (i + 1)] = GROUND_WALL;
}

const ground_type &ground_2d::pixel(int x, int y) const {
  // no boundary check for better performance
  return pixels[(x + 1) + (y + 1) * (width + 2)];
}

ground_type &ground_2d::pixel(int x, int y) {
  return pixels[(x + 1) + (y + 1) * (width + 2)];
}

field::field(int width, int height)
  : ground(width, height) {}

// used in bridge.cpp
ground_2d &field::get_ground() {
  return ground;
}

void field::add(life &life) {
  // if the life is already there, its external status is cleared
  lives[&life] = {};
}

static const int move_delta[][2] = {
  {0, 1},
  {1, 0},
  {0, -1},
  {-1, 0},
};

void field::move(life &life) {
  auto &status = lives[&life];
  int next_x = status.x + move_delta[status.direction][0];
  int next_y = status.y + move_delta[status.direction][1];
  ground_type &next_item = ground.pixel(next_x, next_y);
  if (next_item == GROUND_WALL)
    life.hit_wall();
  else {
    status.x = next_x;
    status.y = next_y;
    if (next_item == GROUND_FOOD) {
      life.take_food();
      next_item = GROUND_NONE;
    }
  }
/*
  std::cout
    << '(' << static_cast<int>(status.x)
    << ','<< static_cast<int>(status.y)
    << ')' << std::endl;
*/
}

void field::turn(life &life, int delta) {
  auto &status = lives[&life];
  if (delta > 0)
    status.direction = (status.direction + 1) % 4;
  else if (delta < 0)
    status.direction = (status.direction + 3) % 4;
}

double field::sense(life &life, ground_type target) {
  auto &status = lives[&life];
  int distance = 0;
  int target_x, target_y;
  ground_type insight;
  do {
    ++distance;
    target_x = status.x + distance * move_delta[status.direction][0];
    target_y = status.y + distance * move_delta[status.direction][1];
    insight = ground.pixel(target_x, target_y);
    // Impossible to see through walls
    if (target != GROUND_WALL && insight == GROUND_WALL)
      return .0;
  } while(insight != target);
  return 1.0 / distance;
}

life::life(field &field, int initial_energy, const genome_type &array)
  : world(field), brain(array), status() {
  status.energy = initial_energy;
  field.add(*this);
}

const internal_status &life::get_status() const {
  return status;
}

void life::hit_wall() {
  --status.energy;
}

void life::take_food() {
  ++status.energy;
}

void life::near_jump_helper(bool jump_if_true,
                            genome_type::iterator &chromo,
                            chromosome_type::iterator &head) {
  // shift the head anyway even if we don't jump
  int delta = static_cast<int>(safe_pop<base_type, 0>(head, *chromo));
  if (jump_if_true)
    head += delta;
}

void life::far_jump_helper(bool jump_if_true,
                           genome_type::iterator &chromo,
                           chromosome_type::iterator &head) {
  // shift the head anyway even if we don't jump
  int delta = static_cast<int>(safe_pop<base_type, 0>(head, *chromo));
  if (jump_if_true) {
    int offset = head - chromo->begin();
    circular_shift(brain, chromo, delta);
    head = chromo->begin() + offset;
  }
}

int life::action(genome_type::iterator &chromo,
                 chromosome_type::iterator &head) {
  const double jump_threshold = .5;
  assert(head >= chromo->begin() && head < chromo->end());
  switch(safe_pop<base_type, 0>(head, *chromo)) {
  case ACTION_MOVE:
    world.move(*this);
    break;
  case ACTION_TURN:
    world.turn(*this, static_cast<int>(safe_pop<base_type, 0>(head, *chromo)));
    break;
  case ACTION_SEE:
    status.working_memory = world.sense(*this, GROUND_WALL);
    break;
  case ACTION_SMELL:
    status.working_memory = world.sense(*this, GROUND_FOOD);
    break;
  case ACTION_AMPLIFY:
    status.working_memory = std::sqrt(status.working_memory);
    break;
  case ACTION_ATTENUATE:
    status.working_memory = status.working_memory * status.working_memory;
    break;
  case ACTION_NEAR_JMP_IF_GREATER:
    near_jump_helper(status.working_memory > jump_threshold, chromo, head);
    break;
  case ACTION_NEAR_JMP_IF_LESS:
    near_jump_helper(status.working_memory < jump_threshold, chromo, head);
    break;
  case ACTION_FAR_JMP_IF_GREATER:
    far_jump_helper(status.working_memory > jump_threshold, chromo, head);
    break;
  case ACTION_FAR_JMP_IF_LESS:
    far_jump_helper(status.working_memory < jump_threshold, chromo, head);
    break;
  default:
    // consume one tick to prevent an infinite loop
    return 1;
  }
  return 1;
}

int life::survive(int actions_limit) {
  if (brain.size() > 0) {
    auto chromo = brain.begin();
    for (auto it = chromo->begin(); actions_limit > 0 && *it != ACTION_STOP;) {
      actions_limit -= action(chromo, it);
      circular_shift(*chromo, it, 0);
    }
  }
  return actions_limit;
}
