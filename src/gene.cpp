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
      out.bit = 7 - (static_cast<int>(pos * array_size * 8) % 8);
    }
    else {
      out.index = -1;
    }
    return out;
  }
  bool operator<(const bitpos &right) const  {
    return (index < right.index)
           || (index == right.index && bit > right.bit);
  }
  void shift(int delta) {
    int newpos = bit - delta;
    if (newpos < 0) {
      index -= (newpos / 8 - 1);
      bit = ((newpos % 8) + 8) % 8;
    }
    else if (newpos >= 8) {
      index -= (newpos / 8);
      bit = newpos % 8;
    }
    else {
      bit = newpos;
    }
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
  EXPECT_THAT(ch_2.raw(), testing::ElementsAreArray({0x80, 0x00}));
}

void gp::chromosome::mutate_inversion(double start, double end) {
  if (start > end)
    std::swap(start, end);

  bitpos pos1, pos2;
  if (bitpos::locate(start, data.size(), pos1).is_valid()
      && bitpos::locate(end, data.size(), pos2).is_valid()) {
    while (pos1 < pos2) {
      char &c1 = data[pos1.index];
      char &c2 = data[pos2.index];
      c2 ^= (c1 & (1 << pos1.bit)) >> pos1.bit << pos2.bit;
      c1 ^= (c2 & (1 << pos2.bit)) >> pos2.bit << pos1.bit;
      c2 ^= (c1 & (1 << pos1.bit)) >> pos1.bit << pos2.bit;
      pos1.shift(1);
      pos2.shift(-1);
    }
  }
}

TEST(chromosome, mutate_inversion) {
  gp::chromosome ch_4(4, 0);
  for (int i = 0; i < 8; ++i)
    ch_4.mutate_bitflip(1.0 * (i * 2 + 1) / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x55, 0x55, 0x00, 0x00));
  ch_4.mutate_inversion(5.0 / 32, 17.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x51, 0x55, 0x40, 0x00));
  ch_4.mutate_inversion(5.0 / 32, 17.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x55, 0x55, 0x00, 0x00));
  ch_4.mutate_inversion(18.0 / 32, 5.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x50, 0xaa, 0xa0, 0x00));
  ch_4.mutate_inversion(29.0 / 32, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));

  // negative cases
  ch_4.mutate_inversion(1.0, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0E100, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0E-100, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(-1.0, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(-1.0E100, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(-1.0E-100, 1.0 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, 1.0);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, 1.0E100);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, 1.0E-100);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, -1.0);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, -1.0E100);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
  ch_4.mutate_inversion(1.0 / 32, -1.0E-100);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x00, 0x0a, 0xaa, 0x14));
}

void gp::chromosome::mutate_deletion(double start, double end) {
  if (start > end)
    std::swap(start, end);

  bitpos head, tail;
  if (bitpos::locate(start, data.size(), tail).is_valid()
      && bitpos::locate(end, data.size(), head).is_valid()) {
    head.shift(1);

    // Copying bits from the head to the tail until the tail reaches the end
    while (static_cast<unsigned int>(tail.index) < data.size()
           && static_cast<unsigned int>(head.index) < data.size()) {
      int request_size = std::min(tail.bit + 1,
                                  head.bit + 1);

      // clean up the upper bits
      int mask = (1 << (head.bit + 1)) - 1;

      int new_value = static_cast<unsigned char>(data[head.index] & mask)
        >> (head.bit + 1 - request_size)
        << (tail.bit + 1 - request_size);

      // clean up the lower bits
      mask = tail.bit == 7 ? 0
                           : static_cast<char>(0x80) >> (6 - tail.bit);

      data[tail.index] &= mask;
      data[tail.index] |= new_value;
      tail.shift(request_size);
      head.shift(request_size);
    }
    tail.shift(-1);

    // if the original tail was equal to begin(), it was shifted to
    // an invalid position.  In such a case, we erase everything.
    if (!tail.is_valid()
        || static_cast<unsigned int>(tail.index) < data.size()) {
      data.erase(data.begin() + tail.index + 1, data.end());
    }
  }
}

TEST(chromosome, mutate_deletion) {
  gp::chromosome ch_4(4, 0);
  for (int i = 0; i < 8; ++i) {
    ch_4.mutate_bitflip(1.0 * i / 32);
    ch_4.mutate_bitflip(1.0 * (i + 24) / 32);
  }
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0xff, 0x00, 0x00, 0xff));

  // delete 1bit
  ch_4.mutate_deletion(1.0 * 3 / 32, 1.0 * 3 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0xfe, 0x00, 0x01, 0xfe));

  // delete 2bits crossing the byte-boundary
  ch_4.mutate_deletion(1.0 * 24 / 32, 1.0 * 23 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0xfe, 0x00, 0x01, 0xf8));

  // delete 1byte without crossing the boundary
  ch_4.mutate_deletion(1.0 * 8 / 32, 1.0 * 15 / 32);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0xfe, 0x01, 0xf8));

  // delete bits crossing multiple boundaries
  ch_4.mutate_deletion(1.0 * 1 / 24, 1.0 * 21 / 24);
  EXPECT_THAT(ch_4.raw(), testing::ElementsAre(0x80));

  // delete bits crossing multiple boundaries
  ch_4.mutate_deletion(1.0 * 7 / 8, 1.0 * 0 / 8);
  EXPECT_THAT(ch_4.raw(), testing::IsEmpty());

  // negative cases
  gp::chromosome ch_negative(2, 0xab);
  ch_negative.mutate_deletion(-0.1, 0.1);
  EXPECT_THAT(ch_negative.raw(), testing::ElementsAre(0xab, 0xab));
  ch_negative.mutate_deletion(0.1, -0.1);
  EXPECT_THAT(ch_negative.raw(), testing::ElementsAre(0xab, 0xab));
  ch_negative.mutate_deletion(1.0E100, 0.1);
  EXPECT_THAT(ch_negative.raw(), testing::ElementsAre(0xab, 0xab));
  ch_negative.mutate_deletion(0.1, -1.0E100);
  EXPECT_THAT(ch_negative.raw(), testing::ElementsAre(0xab, 0xab));
}

void gp::chromosome::mutate_duplication(double start,
                                        double end,
                                        int repeat_count) {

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
