#include <vector>
#include <map>
#include <cmath>
#include <iostream>
#include "body.hpp"

ground_2d::ground_2d(int width, int height)
  : pixels((width + 2) * (height + 2), GROUND_NONE), width(width) {
  for (int i = 0; i < width + 1; ++i)
    pixels[i] = pixels[pixels.size() - 1 - i] = GROUND_WALL;
  for (int i = 0; i < height + 1; ++i)
    pixels[width + 1 + (width + 2) * i]
      = pixels[(width + 2) * (i + 1)] = GROUND_WALL;
}

ground_type ground_2d::get(int x, int y) const {
  return pixels[(x + 1) + (y + 1) * (width + 2)];
}

field::field(int width, int height)
  : ground(width, height) {}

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
  if (ground.get(next_x, next_y) == GROUND_WALL)
    life.hit_wall();
  else {
    status.x = next_x;
    status.y = next_y;
  }
/*
  std::cout
    << '(' << static_cast<int>(status.x)
    << ','<< static_cast<int>(status.y)
    << ')' << std::endl;
*/
}

void field::turn(life &life, neuron_type delta) {
  auto &status = lives[&life];
  if (delta > 0)
    status.direction = (status.direction + 1) % 4;
  else if (delta < 0)
    status.direction = (status.direction + 3) % 4;
}

double field::sense(life &life) {
  auto &status = lives[&life];
  int distance = 0;
  int target_x, target_y;
  do {
    ++distance;
    target_x = status.x + distance * move_delta[status.direction][0];
    target_y = status.y + distance * move_delta[status.direction][1];
  } while(ground.get(target_x, target_y) != GROUND_WALL);
  return 1.0 / distance;
}

life::life(field &field,
           const std::vector<chromosome_type> &array)
  : world(field), brain(array) {
  field.add(*this);
}

void life::hit_wall() {
  std::cout << "Ouch!" << std::endl;
}

void life::far_jump_safely(std::vector<chromosome_type>::iterator &chromo,
                           std::vector<neuron_type>::iterator &args) {
  int delta = static_cast<int>(*(args++));
  int offset = args - chromo->begin();
  chromo += delta;
  if (chromo < brain.begin()) {
    chromo = brain.end() - ((brain.begin() - chromo - 1) % brain.size() + 1);
  }
  else if (chromo >= brain.end()) {
    chromo = brain.begin() + (chromo - brain.end()) % brain.size();
  }
  args = chromo->begin() + offset;
}

int life::action(std::vector<chromosome_type>::iterator &chromo,
                 std::vector<neuron_type>::iterator &args) {
  const double jump_threshold = .5;
  switch(*(args++)) {
  case ACTION_MOVE:
    world.move(*this);
    break;
  case ACTION_TURN:
    world.turn(*this, *(args++));
    break;
  case ACTION_SENSE:
    status.working_memory = world.sense(*this);
    break;
  case ACTION_AMPLIFY:
    status.working_memory = std::sqrt(status.working_memory);
    break;
  case ACTION_ATTENUATE:
    status.working_memory = status.working_memory * status.working_memory;
    break;
  case ACTION_NEAR_JMP_IF_GREATER:
    if (status.working_memory > jump_threshold)
      args += static_cast<int>(*(args++));
    break;
  case ACTION_NEAR_JMP_IF_LESS:
    if (status.working_memory < jump_threshold)
      args += static_cast<int>(*(args++));
    break;
  case ACTION_FAR_JMP_IF_GREATER:
    if (status.working_memory > jump_threshold)
      far_jump_safely(chromo, args);
    break;
  case ACTION_FAR_JMP_IF_LESS:
    if (status.working_memory < jump_threshold)
      far_jump_safely(chromo, args);
    break;
  default:
    return 0;
  }
  return 1;
}

int life::survive(int energy) {
  auto chromo = brain.begin();
  auto it = chromo->begin();
  while (energy > 0 && *it != ACTION_STOP) {
    energy -= action(chromo, it);
    if (it < chromo->begin()) {
      it = chromo->end() - ((chromo->begin() - it - 1) % chromo->size() + 1);
    }
    else if (it >= chromo->end()) {
      it = chromo->begin() + (it - chromo->end()) % chromo->size();
    }
  }
  return energy;
}
