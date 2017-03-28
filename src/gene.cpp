#include <vector>
#include <set>
#include <iostream>
#include <sstream>
#include <random>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "loop.hpp"

gp::rng_base<double> gp::biological_parameters::static_ratio_generator(.0);
gp::rng_base<int> gp::biological_parameters::static_int_generator(0);

void gp::mutation_record::dump(std::ostream &s) const {
  s << type
    << ':' << std::fixed << std::setw(8) << std::setprecision(6) << pos
    << ":" << range
    << ":" << repeat_count;
}

gp::chromosome::chromosome() : data(), mutation_records(), is_recording(false) {}

gp::chromosome::chromosome(int size, base_type initial_value)
  : data(size, initial_value), mutation_records(), is_recording(false) {}

const std::vector<gp::base_type> &gp::chromosome::raw() const {
  return data;
}

double gp::chromosome::pos(int index) const {
  return (.5 + index) / bits();
}

int gp::chromosome::bits() const {
  return BASE_BITS * data.size();
}

int gp::chromosome::size() const {
  return data.size();
}

const std::vector<gp::mutation_record> &gp::chromosome::get_history() const {
  return mutation_records;
}

void gp::chromosome::dump(std::ostream &s) const {
  static const char htoc[] = "0123456789ABCDEF";
  for (auto &c : data) {
    s << htoc[c];
  }
}

void gp::chromosome::dump_history(std::ostream &s, bool is_summary) const {
  if (is_summary) {
    int n[NUM_MUTATION_TYPE] = {};
    for (auto &it : mutation_records) {
      ++n[it.type];
    }
    s << n[0] << ":"
      << n[1] << ":"
      << n[2] << ":"
      << n[3] << ":"
      << n[4] << ":"
      << n[5];
  }
  else {
    for (unsigned int i = 0; i < mutation_records.size(); ++i) {
      if (i > 0) s << '|';
      mutation_records[i].dump(s);
    }
  }
}

void gp::chromosome::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
}

gp::chromosome *gp::chromosome::clone(const biological_parameters &params) const {
  chromosome *cloned = new chromosome();
  if (cloned) {
    cloned->data = data; // simply copying the vector first
    cloned->is_recording = is_recording;
    int n = static_cast<int>(params.mutation_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_bitflip(params.position_generator->next());
    }
    n = static_cast<int>(params.inversion_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_inversion(params.position_generator->next(),
                               params.inversion_range_generator->next());
    }
    n = static_cast<int>(params.duplication_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_duplication(params.position_generator->next(),
                                 params.duplication_range_generator->next(),
                                 params.duplication_repeatcount_generator->next());
    }
    n = static_cast<int>(params.deletion_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_deletion(params.position_generator->next(),
                              params.deletion_range_generator->next());
    }
  }
  return cloned;
}

struct bitpos {
  int index;
  int bit;
  bool is_valid() const {return index >= 0;}
  static bitpos &locate(double pos,
                        size_t array_size,
                        bitpos &out) {
    // Checking pos is enough.  No need to check array_size boundary.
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
  bitpos &shift(unsigned int length, size_t array_size, bitpos &out) {
    out.bit = bit;
    out.index = index + length;
    if (out.index < 0)
      out.index = -1;
    else if (static_cast<unsigned int>(out.index) > array_size)
      out.index = array_size;
    return out;
  }
};

void gp::chromosome::mutate_bitflip(double pos) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_BITSWAP, pos, 0, 0});
  bitpos bitpos;
  if (bitpos::locate(pos, data.size(), bitpos).is_valid()) {
    data[bitpos.index] ^= (1 << bitpos.bit);
  }
}

TEST(chromosome, mutate_bitflip) {
  int N = 100;
  std::vector<char> zeros(N, 0);
  std::vector<char> ones(N, 0xf);
  gp::chromosome ch(N, 0);
  ch.start_recording(/*stop_if_false*/true);
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  ch.start_recording(/*stop_if_false*/false);
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(ones));
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(zeros));
  ch.start_recording(/*stop_if_false*/true);
  ch.mutate_bitflip(+1.0E+100); // invalid (too big)
  ch.mutate_bitflip(-1.0E+100); // invalid (too big & negative)
  ch.mutate_bitflip(+1.0E-100); // valid
  ch.mutate_bitflip(-1.0E-100); // invalid (negative)
  EXPECT_EQ(ch.raw()[0], 8);
  EXPECT_EQ(ch.get_history().size(), 4u + ch.bits());
}

void gp::chromosome::mutate_inversion(double start, int length) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_INVERSION, start, length, 0});
  bitpos pos1, pos2;
  if (length > 1
      && bitpos::locate(start, data.size(), pos1).is_valid()
      && pos1.shift(length, data.size(), pos2).is_valid()) {
    for (--pos2.index; pos1.index < pos2.index; ++pos1.index, --pos2.index) {
      data[pos1.index] ^= data[pos2.index];
      data[pos2.index] ^= data[pos1.index];
      data[pos1.index] ^= data[pos2.index];
    }
  }
}

TEST(chromosome, mutate_inversion) {
  gp::chromosome ch(4, 0);
  ch.mutate_bitflip(ch.pos(1 * gp::BASE_BITS + 3));
  ch.mutate_bitflip(ch.pos(2 * gp::BASE_BITS + 2));
  ch.mutate_bitflip(ch.pos(3 * gp::BASE_BITS + 1));
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 4));

  ch.mutate_inversion(ch.pos(1 * gp::BASE_BITS), 3);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 4, 2, 1));
  ch.mutate_inversion(1.0E-100, 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 2, 1));

  // inversion beyond the right border
  ch.mutate_inversion(ch.pos(2 * gp::BASE_BITS), 100);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));

  // negative cases
  if (!HasFailure()) {
    ch.mutate_inversion(1.0, 2);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(1.0E100, 2);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(-1.0, 2);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(-1.0E100, 2);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(-1.0E-100, 2);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(.5, 1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(.5, 0);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
    ch.mutate_inversion(.5, -1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(4, 0, 1, 2));
  }
}

void gp::chromosome::mutate_deletion(double start, int length) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_DELETION, start, length, 0});
  bitpos pos1, pos2;
  if (length > 0
      && bitpos::locate(start, data.size(), pos1).is_valid()
      && pos1.shift(length, data.size(), pos2).is_valid()) {
    data.erase(data.begin() + pos1.index,
               data.begin() + pos2.index);
  }
}

TEST(chromosome, mutate_deletion) {
  gp::chromosome ch(5, 0);
  ch.mutate_bitflip(ch.pos(1 * gp::BASE_BITS + 3));
  ch.mutate_bitflip(ch.pos(2 * gp::BASE_BITS + 2));
  ch.mutate_bitflip(ch.pos(3 * gp::BASE_BITS + 1));
  ch.mutate_bitflip(ch.pos(4 * gp::BASE_BITS + 0));
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 4, 8));

  // deletion beyond the right border
  ch.mutate_deletion(ch.pos(4 * gp::BASE_BITS), 100);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 4));

  // delete 1 item
  ch.mutate_deletion(ch.pos(0 * gp::BASE_BITS) + 2E-10, 1);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(1, 2, 4));

  // delete 2 items
  ch.mutate_deletion(ch.pos(1 * gp::BASE_BITS), 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(1));

  // negative cases
  if (!HasFailure()) {
    ch.mutate_deletion(-.1, 1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(1));
    ch.mutate_deletion(.5, -1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(1));
    ch.mutate_deletion(1.0E100, 1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(1));
    ch.mutate_deletion(.5, 0);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(1));
    ch.mutate_deletion(.5, -1);
    EXPECT_THAT(ch.raw(), testing::ElementsAre(1));
  }
}

void gp::chromosome::mutate_duplication(double start,
                                        int length,
                                        int repeat_count) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_DUPLICATION, start, length, repeat_count});
  bitpos pos1, pos2;
  if (length > 0
      && bitpos::locate(start, data.size(), pos1).is_valid()
      && pos1.shift(length, data.size(), pos2).is_valid()) {
    for (; repeat_count > 0; --repeat_count) {
      data.insert(data.begin() + pos2.index,
                  data.begin() + pos1.index,
                  data.begin() + pos2.index);
    }
  }
}

TEST(chromosome, mutate_duplication) {
  gp::chromosome ch(3, 0);
  ch.mutate_bitflip(ch.pos(1 * gp::BASE_BITS + 3));
  ch.mutate_bitflip(ch.pos(2 * gp::BASE_BITS + 2));
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2));

  ch.mutate_duplication(ch.pos(1 * gp::BASE_BITS), 2, 1);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 1, 2));
  ch.mutate_duplication(ch.pos(0 * gp::BASE_BITS), 1, 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 0, 0, 1, 2, 1, 2));
  ch.mutate_duplication(ch.pos(6 * gp::BASE_BITS), 100, 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 0, 0, 1, 2, 1, 2, 2, 2));

  ch.mutate_deletion(ch.pos(5 * gp::BASE_BITS), 100);
  ch.mutate_deletion(ch.pos(0 * gp::BASE_BITS), 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2));

  ch.mutate_duplication(ch.pos(2 * gp::BASE_BITS), 1, 2);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 2, 2));
  ch.mutate_duplication(ch.pos(2 * gp::BASE_BITS), 1, 0);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 2, 2));
  ch.mutate_duplication(ch.pos(2 * gp::BASE_BITS), -1, 1);
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0, 1, 2, 2, 2));
}

void gp::chromosome::mutate_single_crossover(double pos,
                                             chromosome &other,
                                             double other_pos) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_SINGLE_CROSSOVER, pos, 0, 0});
  if (other.is_recording)
    other.mutation_records.push_back({MUTATION_TYPE_SINGLE_CROSSOVER, other_pos, 0, 0});
  bitpos bitpos, other_bitpos;
  if (bitpos::locate(pos, data.size(), bitpos).is_valid()
      && bitpos::locate(other_pos,
                        other.data.size(),
                        other_bitpos).is_valid()) {
    int len1 = data.size();
    data.insert(data.begin() + bitpos.index,
                other.data.begin() + other_bitpos.index,
                other.data.end());
    int endpos = bitpos.index + other.data.size() - other_bitpos.index;
    other.data.insert(other.data.begin() + other_bitpos.index,
                      data.begin() + endpos,
                      data.end());
    data.erase(data.begin() + endpos, data.end());
    endpos = other_bitpos.index + len1 - bitpos.index;
    other.data.erase(other.data.begin() + endpos, other.data.end());
  }
}

TEST(chromosome, mutate_single_crossover) {
  gp::chromosome ch1(4, 0);
  gp::chromosome ch2(3, 8);
  ch1.mutate_bitflip(ch1.pos(1 * gp::BASE_BITS + 3));
  ch1.mutate_bitflip(ch1.pos(2 * gp::BASE_BITS + 2));
  ch1.mutate_bitflip(ch1.pos(3 * gp::BASE_BITS + 1));
  ch2.mutate_bitflip(ch2.pos(0 * gp::BASE_BITS + 1));
  ch2.mutate_bitflip(ch2.pos(1 * gp::BASE_BITS + 2));
  ch2.mutate_bitflip(ch2.pos(2 * gp::BASE_BITS + 3));
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 1, 2, 4));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 10, 9));
  ch1.mutate_single_crossover(ch1.pos(3 * gp::BASE_BITS),
                              ch2,
                              ch2.pos(1 * gp::BASE_BITS));
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 1, 2, 10, 9));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 4));
  ch2.mutate_single_crossover(ch2.pos(1 * gp::BASE_BITS),
                              ch1,
                              ch1.pos(0 * gp::BASE_BITS));
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(4));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 0, 1, 2, 10, 9));

  // both are near-1: crossover between the last items
  ch1.mutate_single_crossover(1.0 - 1.0E-10,
                              ch2,
                              1.0 - 1.0E-10);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(9));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 0, 1, 2, 10, 4));

  // both are near-0: crossover between the first items
  ch1.mutate_single_crossover(1.0E-10,
                              ch2,
                              1.0E-10);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(12, 0, 1, 2, 10, 4));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(9));

  if (!HasFailure()) {
      ch1.mutate_single_crossover(1.0,
                                  ch2,
                                  ch2.pos(1 * gp::BASE_BITS));
      EXPECT_THAT(ch1.raw(), testing::ElementsAre(12, 0, 1, 2, 10, 4));
      EXPECT_THAT(ch2.raw(), testing::ElementsAre(9));
  }
}

void gp::chromosome::mutate_double_crossover(double pos,
                                             int range,
                                             chromosome &other,
                                             double other_pos,
                                             int other_range) {
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_DOUBLE_CROSSOVER, pos, range, 0});
  if (other.is_recording)
    other.mutation_records.push_back({MUTATION_TYPE_DOUBLE_CROSSOVER, other_pos, other_range, 0});
  bitpos bitpos1, bitpos2, other_bitpos1, other_bitpos2;
  if (range > 0
      && other_range > 0
      && bitpos::locate(pos, data.size(), bitpos1).is_valid()
      && bitpos1.shift(range, data.size(), bitpos2).is_valid()
      && bitpos::locate(other_pos,
                        other.data.size(),
                        other_bitpos1).is_valid()
      && other_bitpos1.shift(other_range,
                             other.data.size(),
                             other_bitpos2).is_valid()) {
    range = bitpos2.index - bitpos1.index;
    other_range = other_bitpos2.index - other_bitpos1.index;
    data.insert(data.begin() + bitpos1.index,
                other.data.begin() + other_bitpos1.index,
                other.data.begin() + other_bitpos2.index);
    other.data.insert(other.data.begin() + other_bitpos1.index,
                      data.begin() + other_range + bitpos1.index,
                      data.begin() + other_range + bitpos2.index);
    data.erase(data.begin() + bitpos1.index + other_range,
               data.begin() + bitpos1.index + other_range + range);
    other.data.erase(other.data.begin() + other_bitpos1.index + range,
                     other.data.begin() + other_bitpos1.index + range + other_range);
  }
}

TEST(chromosome, mutate_double_crossover) {
  gp::chromosome ch1(4, 0);
  gp::chromosome ch2(3, 8);
  ch1.mutate_bitflip(ch1.pos(1 * gp::BASE_BITS + 3));
  ch1.mutate_bitflip(ch1.pos(2 * gp::BASE_BITS + 2));
  ch1.mutate_bitflip(ch1.pos(3 * gp::BASE_BITS + 1));
  ch2.mutate_bitflip(ch2.pos(0 * gp::BASE_BITS + 1));
  ch2.mutate_bitflip(ch2.pos(1 * gp::BASE_BITS + 2));
  ch2.mutate_bitflip(ch2.pos(2 * gp::BASE_BITS + 3));
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 1, 2, 4));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 10, 9));

  ch1.start_recording(/*stop_if_false*/true);
  ch2.start_recording(/*stop_if_false*/true);

  ch1.mutate_double_crossover(ch1.pos(1 * gp::BASE_BITS),
                              2,
                              ch2,
                              ch2.pos(1 * gp::BASE_BITS),
                              1);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 10, 4));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(12, 1, 2, 9));

  ch2.mutate_double_crossover(ch2.pos(0 * gp::BASE_BITS),
                              2,
                              ch1,
                              ch1.pos(2 * gp::BASE_BITS),
                              1);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 10, 12, 1));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(4, 2, 9));

  // double-crossover beyond the right border
  ch1.mutate_double_crossover(ch1.pos(3 * gp::BASE_BITS),
                              100,
                              ch2,
                              ch2.pos(2 * gp::BASE_BITS),
                              100);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0, 10, 12, 9));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(4, 2, 1));

  // double-crossover with an entire chromosome
  ch1.mutate_double_crossover(ch1.pos(0 * gp::BASE_BITS),
                              1,
                              ch2,
                              ch2.pos(0 * gp::BASE_BITS),
                              100);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(4, 2, 1, 10, 12, 9));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(0));

  // double-crossover between entire chromosomes
  ch1.mutate_double_crossover(ch1.pos(0 * gp::BASE_BITS),
                              100,
                              ch2,
                              ch2.pos(0 * gp::BASE_BITS),
                              100);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(4, 2, 1, 10, 12, 9));

  // negative range
  ch1.mutate_double_crossover(ch1.pos(0 * gp::BASE_BITS),
                              100,
                              ch2,
                              ch2.pos(2 * gp::BASE_BITS),
                              -1);
  EXPECT_THAT(ch1.raw(), testing::ElementsAre(0));
  EXPECT_THAT(ch2.raw(), testing::ElementsAre(4, 2, 1, 10, 12, 9));
  ch1.mutate_double_crossover(ch1.pos(0 * gp::BASE_BITS),
                              -1,
                              ch2,
                              ch2.pos(2 * gp::BASE_BITS),
                              1);
  EXPECT_EQ(ch1.get_history().size(), 7u);
  EXPECT_EQ(ch2.get_history().size(), 7u);
}

TEST(DISABLED_global, vector) {
  std::vector<int> v1{0, 1, 2, 3, 4};
  std::vector<int> v2{0};
  v2 = v1;
  v1[0] = 100;
  EXPECT_THAT(v1, testing::ElementsAre(100, 1, 2, 3, 4));
  EXPECT_THAT(v2, testing::ElementsAre(0, 1, 2, 3, 4));
}

gp::life::life() : chromos(), generation(0), is_recording(false) {}

gp::life::life(std::vector<int> chromo_struct)
  : chromos(chromo_struct.size(), nullptr),
    generation(0),
    is_recording(false) {
  for (size_t i = 0; i < chromo_struct.size(); ++i) {
    if (chromo_struct[i] > 0) {
      chromos[i] = new chromosome(chromo_struct[i], 0);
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

gp::life *gp::life::clone(const biological_parameters &params) const {
  life *cloned = new life();
  if (cloned) {
    cloned->generation = generation + 1;
    cloned->is_recording = is_recording;
    cloned->chromos.resize(chromos.size());
    for (size_t i = 0; i < chromos.size(); ++i) {
      cloned->chromos[i] = chromos[i]->clone(params);
    }
  }
  return cloned;
}

void gp::life::dump(std::ostream &s) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (i > 0) s << '|';
    s << i << ':';
    if (chromos[i]) {
      chromos[i]->dump(s);
    }
  }
}

void gp::life::dump_history(std::ostream &s) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (i > 0) s << '|';
    s << i << ':';
    if (chromos[i]) {
      chromos[i]->dump_history(s, /*is_summary*/true);
    }
  }
}

void gp::life::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
  for (auto &it : chromos) {
    if (it)
      it->start_recording(stop_if_false);
  }
}

int gp::life::spawn(const life &mate,
                    const biological_parameters &params,
                    life *&child1,
                    life *&child2) const {
  child1 = child2 = nullptr;
  if (chromos.size() != mate.chromos.size())
    return 0;

  life *clone1 = clone(params);
  life *clone2 = mate.clone(params);
  if (clone1 && clone2) {
    for (unsigned int i = 0; i < chromos.size(); ++i) {
      // assuming all chromosomes are not nullptr
      chromosome &chromo1 = *clone1->chromos[i];
      chromosome &chromo2 = *clone2->chromos[i];
      int smaller_chromosome_len = std::min(chromo1.size(),
                                            chromo2.size());
      int n = static_cast<int>(smaller_chromosome_len
                               * params.single_crossover_ratio_per_base);
      for (int j = 0; j < n; ++j) {
        chromo1.mutate_single_crossover(params.position_generator->next(),
                                        chromo2,
                                        params.position_generator->next());
      }
      n = static_cast<int>(smaller_chromosome_len
                           * params.double_crossover_ratio_per_base);
      for (int j = 0; j < n; ++j) {
        chromo1.mutate_double_crossover(params.position_generator->next(),
                                        params.crossover_range_generator->next(),
                                        chromo2,
                                        params.position_generator->next(),
                                        params.crossover_range_generator->next());
      }
    }
    child1 = clone1;
    child2 = clone2;
    return 2;
  }
  else if (clone1) {
    child1 = clone1;
    return 1;
  }
  else if (clone2) {
    child1 = clone2;
    return 1;
  }
  return 0;
}

TEST(life, basic) {
  std::stringstream ss;
  gp::life l0({3, 1, 0, -4, 4});
  l0.dump(ss);
  EXPECT_STREQ(ss.str().c_str(), "0:000|1:0|2:|3:|4:0000");

  const int chromo_size = 16;
  gp::life l1({chromo_size, chromo_size});
  gp::life l2({chromo_size, chromo_size});
  l1.start_recording(/*stop_if_false*/true);
  l2.start_recording(/*stop_if_false*/true);

  const unsigned int ultimate_seed = 42;

  gp::biological_parameters bp;
  bp.mutation_ratio_per_base = 1.0 / chromo_size;
  bp.deletion_ratio_per_base = 1.0 / chromo_size;
  bp.inversion_ratio_per_base = 1.0 / chromo_size;
  bp.duplication_ratio_per_base = 1.0 / chromo_size;
  bp.single_crossover_ratio_per_base = 2.0 / chromo_size;
  bp.double_crossover_ratio_per_base = 2.0 / chromo_size;

  gp::rng_real uniform_dist(ultimate_seed);
  bp.position_generator = &uniform_dist;

  gp::rng_int_norm deletion_range_dist(ultimate_seed, /*mean*/6, /*sd*/2);
  gp::rng_int_norm inversion_range_dist(ultimate_seed, /*mean*/10, /*sd*/2);
  gp::rng_int_norm duplication_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm duplication_repeatcount_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm crossover_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  bp.deletion_range_generator = &deletion_range_dist;
  bp.inversion_range_generator = &inversion_range_dist;
  bp.duplication_range_generator = &duplication_range_dist;
  bp.duplication_repeatcount_generator = &duplication_repeatcount_dist;
  bp.crossover_range_generator = &crossover_range_dist;

  gp::life *child1, *child2;
  EXPECT_EQ(l1.spawn(l2, bp, child1, child2), 2);

  child1->dump(std::cout);
  std::cout << std::endl;
  child1->dump_history(std::cout);
  std::cout << std::endl;
  child2->dump(std::cout);
  std::cout << std::endl;
  child2->dump_history(std::cout);
  std::cout << std::endl;
  delete child1;
  delete child2;
}

gp::pool::pool(int n, const std::vector<int> &protobiont)
  : lives(n, nullptr), is_recording(false) {
  for (int i = 0; i < n; ++i) {
    lives[i] = new life(protobiont);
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

void gp::pool::dump(std::ostream &s) const {
  for (size_t i = 0; i < lives.size(); ++i) {
    if (lives[i]) {
      s << '[' << i << "]";
      lives[i]->dump(s);
      s << std::endl;
      lives[i]->dump_history(s);
      s << std::endl;
    }
  }
}

gp::biological_parameters &gp::pool::params() {
  return bp;
}

void gp::pool::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
  for (auto &it : lives) {
    if (it) it->start_recording(stop_if_false);
  }
}

void combination2(unsigned int num_items,
                  double d,
                  int &a,
                  int &b) {
  if (num_items >= 2 && d >= .0 && d < 1.0) {
    int all_comb = num_items * (num_items - 1) / 2;
    int comb_idx = static_cast<int>(d * all_comb) - 1;
    int col = (std::sqrt(9 + 8 * comb_idx) - 3) / 2;
    a = col + 2;
    b = comb_idx - col * (col + 3) / 2;
  }
  else
    a = b = 0;
}

TEST(global, combination) {
  int N = 100;
  int a, b;
  std::set<long> results;
  unsigned int comb = N * (N - 1) / 2;
  for (unsigned int i = 0; i < comb; ++i) {
    combination2(N, (.5 + i) / comb, a, b);
    EXPECT_GE(a, 0);
    EXPECT_LT(a, N);
    EXPECT_GE(b, 0);
    EXPECT_LT(b, N);
    EXPECT_NE(a, b);
    results.insert(static_cast<long>(a) << 32 | b);
  }
  EXPECT_EQ(results.size(), comb);

  double negative_cases[] = {
    -1.0E100, 1.0E100, -1.0E-100
  };
  for (double d : negative_cases) {
    combination2(N, d, a, b);
    EXPECT_EQ(a, 0);
    EXPECT_EQ(b, 0);
  }
}

void gp::pool::next_generation() {
  int num_lives = lives.size();
  int couples = static_cast<int>(bp.coupling_rates_per_generation * num_lives);
  for (int i = 0; i < couples; ++i) {
    int idx1, idx2;
    combination2(num_lives, bp.position_generator->next(), idx1, idx2);
    gp::life *child1, *child2;
    int n = lives[idx1]->spawn(*lives[idx2], bp, child1, child2);
    if (n >= 1) lives.push_back(child1);
    if (n >= 2) lives.push_back(child2);
  }
}

TEST(pool, basic) {
  const unsigned int ultimate_seed = 42;
  const int chromo_size = 16;

  gp::rng_real uniform_dist(ultimate_seed);
  gp::rng_int_norm deletion_range_dist(ultimate_seed, /*mean*/6, /*sd*/2);
  gp::rng_int_norm inversion_range_dist(ultimate_seed, /*mean*/10, /*sd*/2);
  gp::rng_int_norm duplication_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm duplication_repeatcount_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm crossover_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);

  gp::pool pool(2, {chromo_size, chromo_size});
  pool.start_recording(true);
  pool.dump(std::cout);

  auto &bp = pool.params();
  bp.coupling_rates_per_generation = .5;
  bp.mutation_ratio_per_base = 1.0 / chromo_size;
  bp.deletion_ratio_per_base = 1.0 / chromo_size;
  bp.inversion_ratio_per_base = 1.0 / chromo_size;
  bp.duplication_ratio_per_base = 1.0 / chromo_size;
  bp.single_crossover_ratio_per_base = 1.0 / chromo_size;
  bp.double_crossover_ratio_per_base = 1.0 / chromo_size;
  bp.position_generator = &uniform_dist;
  bp.deletion_range_generator = &deletion_range_dist;
  bp.inversion_range_generator = &inversion_range_dist;
  bp.duplication_range_generator = &duplication_range_dist;
  bp.duplication_repeatcount_generator = &duplication_repeatcount_dist;
  bp.crossover_range_generator = &crossover_range_dist;

  for (int i = 0; i < 10; ++i) {
    pool.next_generation();
  }
  pool.dump(std::cout);
}
