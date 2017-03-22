#include <vector>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <random>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "loop.hpp"

gp::chromosome::chromosome(int size, char initial_value) {
  data.resize(size, initial_value);
}

const std::vector<char> &gp::chromosome::raw() const {
  return data;
}

void gp::chromosome::dump(std::ostream &s) {
  for (auto &c : data) {
    s << std::hex << std::setw(2) << std::setfill('0')
      << static_cast<int>(static_cast<unsigned char>(c));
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
      out.bit = static_cast<int>(pos * array_size * 8) % 8;
    }
    else {
      out.index = -1;
    }
    return out;
  }
};

void gp::chromosome::mutate_bitflip(double pos) {
  bitpos bitpos;
  if (bitpos.locate(pos, data.size(), bitpos).is_valid()) {
    auto old_value = data[static_cast<int>(bitpos.index)];
    data[static_cast<int>(bitpos.index)] = old_value ^ (1 << bitpos.bit);
  }
}

void gp::chromosome::mutate_inversion(double start, double end) {

}

void gp::chromosome::mutate_deletion(double start, double end) {

}

void gp::chromosome::mutate_duplication(double start,
                                        double end,
                                        int repeat_count) {

}

TEST(chromosome, mutation) {
  gp::chromosome ch_2(2, 0);
  for (int i = -0; i < 16; ++i) {
    ch_2.mutate_bitflip(1.0 * i / 16);
  }
  EXPECT_THAT(ch_2.raw(), testing::ElementsAreArray({0xff, 0xff}));
  for (int i = 0; i < 16; ++i) {
    ch_2.mutate_bitflip(1.0 * i / 16);
  }
  EXPECT_THAT(ch_2.raw(), testing::ElementsAreArray({0x00, 0x00}));
  ch_2.mutate_bitflip(+1.0E+100); // invalid (too big)
  ch_2.mutate_bitflip(-1.0E+100); // invalid (too big & negative)
  ch_2.mutate_bitflip(+1.0E-100); // valid
  ch_2.mutate_bitflip(-1.0E-100); // invalid (negative)
  EXPECT_THAT(ch_2.raw(), testing::ElementsAreArray({0x01, 0x00}));
}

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
/*
TEST(life, basic) {
  gp::life l2({3, 1, 0, -4}, 0xDE);
  l2.dump(std::cout);
}
*/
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

/*TEST(pool, basic) {
  gp::rng r1;
  gp::pool pool1(r1, 3);
  pool1.dump(std::cout);

  gp::rng_normal r2;
  gp::pool pool2(r2, 3);
  pool2.dump(std::cout);
}*/
