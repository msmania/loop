#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <list>
#include <fstream>
#include "gp.hpp"

gp::mutation_record::mutation_record(mutation_type type,
                                     double pos,
                                     int range,
                                     int repeat_count)
  : type(type), pos(pos), range(range), repeat_count(repeat_count) {}

void gp::mutation_record::dump(std::ostream &s) const {
  s << type
    << ':' << std::fixed << std::setw(8) << std::setprecision(6) << pos
    << ':' << range
    << ':' << repeat_count;
}

gplog::record *gp::mutation_record::clone() const {
  return new gp::mutation_record(*this);
}

int gp::chromosome::bits() const {
  return BASE_BITS * data.size();
}

double gp::chromosome::pos(int index) const {
  return (.5 + index) / bits();
}

const logger &gp::chromosome::get_history() const {
  return mutation_records;
}

void gp::chromosome::dump(std::ostream &s) const {
  static const char htoc[] = "0123456789ABCDEF";
  for (auto &c : data) {
    s << htoc[c];
  }
}

TEST(chromosome, mutate_bitflip) {
  int N = 100;
  const std::vector<char> zeros(N, 0);
  const std::vector<char> ones(N, 0xf);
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

void gp::cell::dump(std::ostream &s) const {
  s << id << ','
    << generation << ','
    << std::fixed << std::setw(8) << std::setprecision(6) << fitness << ',';
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (i > 0) s << '|';
    if (chromos[i]) {
      chromos[i]->dump(s);
    }
  }
  s << std::endl;
}

TEST(chromosome, export) {
  gp::chromosome ch(5, 1);
  ch.mutate_bitflip(ch.pos(0 * gp::BASE_BITS + 0));
  ch.mutate_bitflip(ch.pos(1 * gp::BASE_BITS + 1));
  ch.mutate_bitflip(ch.pos(2 * gp::BASE_BITS + 2));
  ch.mutate_bitflip(ch.pos(3 * gp::BASE_BITS + 3));
  EXPECT_THAT(ch.raw(), testing::ElementsAre(9, 5, 3, 0, 1));

  chromosome_type exported = ch.export_array();
  EXPECT_THAT(exported, testing::ElementsAre(0x95, 0x30, 0x10));

  ch.mutate_deletion(ch.pos(2 * gp::BASE_BITS), 3);
  exported = ch.export_array();
  EXPECT_THAT(exported, testing::ElementsAre(0x95));

  ch.mutate_deletion(ch.pos(0 * gp::BASE_BITS), 2);
  exported = ch.export_array();
  EXPECT_THAT(exported, testing::ElementsAre(0));
}

void gp::cell::dump_history(std::ostream &s) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    s << 'c' << i << std::endl;
    chromos[i]->get_history().dump(s);
  }
}

TEST(cell, basic) {
  std::stringstream ss;
  gp::cell l0({3, 1, 0, -4, 4});
  l0.dump(ss);
  EXPECT_STREQ(ss.str().c_str(), "0,0,0.000000,000|0|||0000\n");

  const int chromo_size = 16;
  gp::cell l1({chromo_size, chromo_size});
  gp::cell l2({chromo_size, chromo_size});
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
  bp.ratio_generator = &uniform_dist;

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

  gp::cell *child1, *child2;
  l1.spawn(l2, bp, child1, child2);
/*
  child1->dump(std::cout);
  child1->dump_history(std::cout);
  child2->dump(std::cout);
  child2->dump_history(std::cout);
*/
  delete child1;
  delete child2;
}

void gp::pool::dump(std::ostream &s) const {
  for (size_t i = 0; i < cells.size(); ++i) {
    if (cells[i]) {
      cells[i]->dump(s);
    }
  }
}

void gp::pool::dump_history(std::ostream &s) const {
  for (size_t i = 0; i < cells.size(); ++i) {
    if (cells[i]) {
      //s << '#' << cells[i]->get_id() << std::endl;
      cells[i]->dump(s);
      cells[i]->dump_history(s);
    }
  }
}

const std::vector<gp::cell*> &gp::pool::get_cells() const {
  return cells;
}

const gp::cell &gp::pool::get_best() const {
  return *champion;
}

TEST(pool, basic) {
  const unsigned int ultimate_seed = 42;
  const int chromo_size = 16;
  const int test_generation = 10;

  gp::rng_real uniform_dist(ultimate_seed);
  gp::rng_int_norm deletion_range_dist(ultimate_seed, /*mean*/6, /*sd*/2);
  gp::rng_int_norm inversion_range_dist(ultimate_seed, /*mean*/10, /*sd*/2);
  gp::rng_int_norm duplication_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm duplication_repeatcount_dist(ultimate_seed, /*mean*/4, /*sd*/2);
  gp::rng_int_norm crossover_range_dist(ultimate_seed, /*mean*/4, /*sd*/2);

  gp::biological_parameters bp = {};
  bp.coupling_rates_per_generation = .5;
  bp.mutation_ratio_per_base = 1.0 / chromo_size;
  bp.deletion_ratio_per_base = 1.0 / chromo_size;
  bp.inversion_ratio_per_base = 1.0 / chromo_size;
  bp.duplication_ratio_per_base = 1.0 / chromo_size;
  bp.single_crossover_ratio_per_base = 1.0 / chromo_size;
  bp.double_crossover_ratio_per_base = 1.0 / chromo_size;
  bp.ratio_generator = &uniform_dist;
  bp.deletion_range_generator = &deletion_range_dist;
  bp.inversion_range_generator = &inversion_range_dist;
  bp.duplication_range_generator = &duplication_range_dist;
  bp.duplication_repeatcount_generator = &duplication_repeatcount_dist;
  bp.crossover_range_generator = &crossover_range_dist;

  // If the rate is 1.0, natural selection can happen when
  // a life having a better fitness is born.
  bp.selection_rates_per_generation = 2.0;
  gp::pool pool1(2, {chromo_size, chromo_size});
  pool1.start_recording(true);
  global_logger.start_recording(true);
  pool1.params() = bp;
  for (int i = 0; i < test_generation; ++i) {
    pool1.next_generation();
  }
  EXPECT_EQ(pool1.get_cells().size(), 2u << test_generation);
/*
  global_logger.save("loop.log");
  std::ofstream outfile;
  outfile.open("out");
  if (outfile.is_open()) {
    pool1.dump(outfile);
    outfile.close();
  }
  outfile.open("history");
  if (outfile.is_open()) {
    pool1.dump_history(outfile);
    outfile.close();
  }
  const auto &sample = pool1.get_best();
  sample.dump(std::cout);
  sample.dump_history(std::cout);
*/

  bp.selection_rates_per_generation = .0;
  gp::pool pool2(2, {chromo_size, chromo_size});
  pool2.params() = bp;
  for (int i = 0; i < test_generation; ++i) {
    pool2.next_generation();
  }
  EXPECT_EQ(pool2.get_cells().size(), 0u);
}
