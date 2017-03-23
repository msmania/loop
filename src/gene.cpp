#include <vector>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <random>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "loop.hpp"

gp::chromosome::chromosome(int size, base_type initial_value) {
  data.resize(size, initial_value);
}

const std::vector<gp::base_type> &gp::chromosome::raw() const {
  return data;
}

double gp::chromosome::pos(int index) const {
  return 1.0 * index / bits();
}

int gp::chromosome::bits() const {
  return BASE_BITS * data.size();
}

void gp::chromosome::dump(std::ostream &s) {
  for (auto &c : data) {
    s << std::hex << std::setw(2) << std::setfill('0')
      << static_cast<int>(c);
  }
}

struct bitpos {
  int index;
  int bit;
  bool is_valid() const {return index >= 0;}
  static bitpos &locate(double pos,
                        size_t array_size,
                        bitpos &out) {
    if (pos >= .0 && pos < 1.0) {
      out.index = static_cast<int>(pos * array_size);
      out.bit = gp::BASE_BITS - 1
                - (static_cast<int>(pos * array_size * gp::BASE_BITS)
                   % gp::BASE_BITS);
    }
    else {
      out.index = -1;
    }
    return out;
  }
};

void gp::chromosome::mutate_bitflip(double pos) {
  bitpos bitpos;
  if (bitpos::locate(pos, data.size(), bitpos).is_valid()) {
    data[bitpos.index] ^= (1 << bitpos.bit);
  }
}

TEST(chromosome, mutate_bitflip) {
  gp::chromosome ch_2(2, 0);
  for (int i = 0; i < ch_2.bits(); ++i) {
    ch_2.mutate_bitflip(ch_2.pos(i));
  }
  EXPECT_THAT(ch_2.raw(), testing::ElementsAre(0xf, 0xf));
  for (int i = 0; i < ch_2.bits(); ++i) {
    ch_2.mutate_bitflip(ch_2.pos(i));
  }
  EXPECT_THAT(ch_2.raw(), testing::ElementsAre(0, 0));
  ch_2.mutate_bitflip(+1.0E+100); // invalid (too big)
  ch_2.mutate_bitflip(-1.0E+100); // invalid (too big & negative)
  ch_2.mutate_bitflip(+1.0E-100); // valid
  ch_2.mutate_bitflip(-1.0E-100); // invalid (negative)
  EXPECT_THAT(ch_2.raw(), testing::ElementsAre(8, 0));
}

void gp::chromosome::mutate_inversion(double start, double end) {
  if (start > end)
    std::swap(start, end);

  bitpos pos1, pos2;
  if (bitpos::locate(start, data.size(), pos1).is_valid()
      && bitpos::locate(end, data.size(), pos2).is_valid()) {
    for (; pos1.index < pos2.index; ++pos1.index, --pos2.index) {
      data[pos1.index] ^= data[pos2.index];
      data[pos2.index] ^= data[pos1.index];
      data[pos1.index] ^= data[pos2.index];
    }
  }
}

TEST(chromosome, mutate_inversion) {
  gp::chromosome ch_4(4, 0);
  ch_4.mutate_bitflip(ch_4.pos(1 * gp::BASE_BITS + 3));
  ch_4.mutate_bitflip(ch_4.pos(2 * gp::BASE_BITS + 2));
  ch_4.mutate_bitflip(ch_4.pos(3 * gp::BASE_BITS + 1));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2, 4));
  ch_4.mutate_inversion(ch_4.pos(3 * gp::BASE_BITS),
                        ch_4.pos(1 * gp::BASE_BITS));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
  ch_4.mutate_inversion(ch_4.pos(1 * gp::BASE_BITS + 1),
                        ch_4.pos(1 * gp::BASE_BITS));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));

  // negative cases
  if (!HasFailure()) {
    ch_4.mutate_inversion(1.0, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0E100, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0E-100, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(-1.0, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(-1.0E100, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(-1.0E-100, 1.0 / 32);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, 1.0);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, 1.0E100);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, 1.0E-100);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, -1.0);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, -1.0E100);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
    ch_4.mutate_inversion(1.0 / 32, -1.0E-100);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 4, 2, 1));
  }
}

void gp::chromosome::mutate_deletion(double start, double end) {
  if (start > end)
    std::swap(start, end);

  bitpos head, tail;
  if (bitpos::locate(start, data.size(), tail).is_valid()
      && bitpos::locate(end, data.size(), head).is_valid()) {
    data.erase(data.begin() + tail.index,
               data.begin() + head.index + 1);
  }
}

TEST(chromosome, mutate_deletion) {
  gp::chromosome ch_4(4, 0);
  ch_4.mutate_bitflip(ch_4.pos(1 * gp::BASE_BITS + 3));
  ch_4.mutate_bitflip(ch_4.pos(2 * gp::BASE_BITS + 2));
  ch_4.mutate_bitflip(ch_4.pos(3 * gp::BASE_BITS + 1));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2, 4));

  // delete 1 item
  ch_4.mutate_deletion(ch_4.pos(0 * gp::BASE_BITS) + 2E-10,
                       ch_4.pos(0 * gp::BASE_BITS));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1, 2, 4));

  // delete 2 items
  ch_4.mutate_deletion(ch_4.pos(2 * gp::BASE_BITS),
                       ch_4.pos(1 * gp::BASE_BITS + 1));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1));

  // negative cases
  if (!HasFailure()) {
    ch_4.mutate_deletion(-0.1, 0.1);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1));
    ch_4.mutate_deletion(0.1, -0.1);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1));
    ch_4.mutate_deletion(1.0E100, 0.1);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1));
    ch_4.mutate_deletion(0.1, -1.0E100);
    EXPECT_THAT(ch_4.raw(), testing::ElementsAre(1));
  }
}

void gp::chromosome::mutate_duplication(double start,
                                        double end,
                                        int repeat_count) {
  if (start > end)
    std::swap(start, end);

  bitpos pos1, pos2;
  if (bitpos::locate(start, data.size(), pos1).is_valid()
      && bitpos::locate(end, data.size(), pos2).is_valid()) {
    for (; repeat_count > 0; --repeat_count) {
      data.insert(data.begin() + pos2.index + 1,
                  data.begin() + pos1.index,
                  data.begin() + pos2.index + 1);
    }
  }
}

TEST(chromosome, mutate_duplication) {
  gp::chromosome ch_4(3, 0);
  ch_4.mutate_bitflip(ch_4.pos(1 * gp::BASE_BITS + 3));
  ch_4.mutate_bitflip(ch_4.pos(2 * gp::BASE_BITS + 2));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2));

  ch_4.mutate_duplication(ch_4.pos(2 * gp::BASE_BITS),
                          ch_4.pos(1 * gp::BASE_BITS),
                          1);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2, 1, 2));
  ch_4.mutate_duplication(ch_4.pos(0 * gp::BASE_BITS),
                          ch_4.pos(0 * gp::BASE_BITS),
                          2);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 0, 0, 1, 2, 1, 2));
  ch_4.mutate_deletion(ch_4.pos(1 * gp::BASE_BITS),
                       ch_4.pos(4 * gp::BASE_BITS));
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2));
  ch_4.mutate_duplication(ch_4.pos(2 * gp::BASE_BITS),
                          ch_4.pos(2 * gp::BASE_BITS),
                          2);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2, 2, 2));
  ch_4.mutate_duplication(ch_4.pos(2 * gp::BASE_BITS),
                          ch_4.pos(2 * gp::BASE_BITS),
                          0);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0, 1, 2, 2, 2));
}

/*
gp::life::life(std::vector<int> structure, char initial_value) {
  chromos.resize(structure.size(), nullptr);
  for (size_t i = 0; i < structure.size(); ++i) {
    if (structure[i] > 0) {
      chromos[i] = new chromosome(structure[i], initial_value);
    }
  }
}

gp::life::~life() {
  for (auto &p : chromos) {
    if (p) {
      delete p;
      p = nullptr;
    }
  }
}

void gp::life::dump(std::ostream &s) {
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (i > 0) s << '|';
    s << i << ':';
    if (chromos[i]) {
      chromos[i]->dump(s);
    }
  }
  s << std::endl;
}

TEST(life, basic) {
  gp::life l2({3, 1, 0, -4}, 0xDE);
  l2.dump(std::cout);
}

gp::pool::pool(rng &creator, int n) : creator(creator) {
  lives.resize(n, nullptr);
  for (int i = 0; i < n; ++i) {
    lives[i] = new life({4, 4, 2}, creator.next() * 0x100);
  }
}

gp::pool::~pool() {
  for (auto &p : lives) {
    if (p) {
      delete p;
      p = nullptr;
    }
  }
}

void gp::pool::dump(std::ostream &s) {
  for (size_t i = 0; i < lives.size(); ++i) {
    if (lives[i]) {
      s << '[' << i << "] ";
      lives[i]->dump(s);
    }
  }
  s << std::endl;
}

TEST(pool, basic) {
  gp::rng r1;
  gp::pool pool1(r1, 3);
  pool1.dump(std::cout);

  gp::rng_normal r2;
  gp::pool pool2(r2, 3);
  pool2.dump(std::cout);
}
*/
