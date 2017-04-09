#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <list>
#include <fstream>
#include "gp.hpp"

int gp::chromosome::bits() const {
  return BASE_BITS * data.size();
}

double gp::chromosome::pos(int index) const {
  return (.5 + index) / bits();
}

const logger &gp::chromosome::get_history() const {
  return mutation_records;
}

TEST(parameters, inout) {
  std::stringstream ss1;
  gp::parameterset_base bp;
  bp.dump(ss1);
  EXPECT_STREQ(ss1.str().c_str(),
    "mutation_ratio_per_base = 0,1\n"
    "deletion_ratio_per_base = 0,1\n"
    "deletion_range_generator = 0,1\n"
    "duplication_ratio_per_base = 0,1\n"
    "duplication_range_generator = 0,1\n"
    "duplication_repeatcount_generator = 0,1\n"
    "inversion_ratio_per_base = 0,1\n"
    "inversion_range_generator = 0,1\n"
    "single_crossover_ratio_per_base = 0,1\n"
    "double_crossover_ratio_per_base = 0,1\n"
    "crossover_range_generator = 0,1\n"
    "coupling_rates_per_generation = 0,1\n"
    "selection_rates_per_generation = 0\n");

  ss1.str("unsupported = 0\n"
         "mutation_ratio_per_base = 10\n"
         "deletion_ratio_per_base = 0,-10\n"
         "deletion_range_generator = 1.0e-5, 2\n"
         "duplication_ratio_per_base = 1,3");
  bp.load(ss1);
  std::stringstream ss2;
  ss2.str("");
  bp.dump(ss2);
  EXPECT_STREQ(ss2.str().c_str(),
    "mutation_ratio_per_base = 0,1\n"
    "deletion_ratio_per_base = 0,-10\n"
    "deletion_range_generator = 1e-05,2\n"
    "duplication_ratio_per_base = 1,3\n"
    "duplication_range_generator = 0,1\n"
    "duplication_repeatcount_generator = 0,1\n"
    "inversion_ratio_per_base = 0,1\n"
    "inversion_range_generator = 0,1\n"
    "single_crossover_ratio_per_base = 0,1\n"
    "double_crossover_ratio_per_base = 0,1\n"
    "crossover_range_generator = 0,1\n"
    "coupling_rates_per_generation = 0,1\n"
    "selection_rates_per_generation = 0\n");

  std::ifstream infile("loop.cfg");
  EXPECT_EQ(infile.is_open(), true);
  bp.load(infile);
  infile.close();
  std::stringstream ss3;
  bp.dump(ss3);
  EXPECT_STREQ(ss3.str().c_str(),
    "mutation_ratio_per_base = 0.125,0.1\n"
    "deletion_ratio_per_base = 0.0625,0.1\n"
    "deletion_range_generator = 6,2\n"
    "duplication_ratio_per_base = 0.0625,0.1\n"
    "duplication_range_generator = 4,2\n"
    "duplication_repeatcount_generator = 2,0.5\n"
    "inversion_ratio_per_base = 0.03125,0.1\n"
    "inversion_range_generator = 10,2\n"
    "single_crossover_ratio_per_base = 0.03125,0.1\n"
    "double_crossover_ratio_per_base = 0.015625,0.1\n"
    "crossover_range_generator = 4,2\n"
    "coupling_rates_per_generation = 0.3,0.1\n"
    "selection_rates_per_generation = 1\n");
}

TEST(chromosome, mutate_bitflip) {
  int N = 100;
  const std::vector<char> zeros(N, 0);
  const std::vector<char> ones(N, 0xf);
  gp::chromosome ch(N, 0);
  ch.recording_level() = LOG_NOISE;
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  ch.recording_level() = LOG_IMPORTANT;
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(ones));
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(zeros));
  ch.recording_level() = LOG_NOISE;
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

  ch1.recording_level() = LOG_NOISE;
  ch2.recording_level() = LOG_NOISE;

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

void gp::cell::dump_history(std::ostream &s, const char *prefix) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    std::string prefix_str = std::string(prefix) + std::to_string(i) + ',';
    chromos[i]->get_history().dump(s, prefix_str.c_str());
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
  l1.set_recording_level(LOG_NOISE);
  l2.set_recording_level(LOG_NOISE);

  gp::parameterset_base usual;

  gp::cell *child1, *child2;
  l1.spawn(l2, usual, child1, child2);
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
      std::string prefix = std::to_string(cells[i]->get_id()) + ',';
      cells[i]->dump_history(s, prefix.c_str());
    }
  }
}

const std::vector<gp::cell*> &gp::pool::get_cells() const {
  return cells;
}

TEST(pool, coupling) {
  const int chromo_size = 16;
  const int test_generation = 1;
  gp::parameterset_base bp;
  bp.init_with_usual_set(42);

  // Ensure each generation has 2^(N+1)-2 cells
  gp::rng_base coupling_ratio_dist(.5);
  bp.coupling_rates_per_generation = &coupling_ratio_dist;

  // Ensure natural selection does not happen
  gp::rng_base always_negative(-0.1);
  bp.natural_selection_dice = &always_negative;

  gp::pool pool1(2, {chromo_size, chromo_size}, bp);
  pool1.set_recording_level(LOG_INFO);
  pool1.pool_history.recording_level = LOG_NOISE;
  for (int i = 0; i < test_generation; ++i) {
    pool1.next_generation();
  }
  EXPECT_EQ(pool1.get_cells().size(), (2u << (test_generation + 1)) - 2);
  pool1.pool_history.save("loop.log", "#");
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

  // Ensure nothing is selected
  bp.selection_rates_per_generation = .0;

  // Revert the dice to the default
  bp.natural_selection_dice = &bp.uniform_dist;

  gp::pool pool2(2, {chromo_size, chromo_size}, bp);
  for (int i = 0; i < test_generation; ++i) {
    pool2.next_generation();
  }
  EXPECT_EQ(pool2.get_cells().size(), 0u);
}

TEST(pool, main) {
  const int chromo_size = 16;
  const int test_generation = 20;
  gp::parameterset_base bp;
  bp.init_with_usual_set(42);

  gp::pool earth(2, {chromo_size, chromo_size}, bp);
  earth.pool_history.recording_level = LOG_INFO;
  earth.set_recording_level(LOG_INFO);

  for (int i = 0; i < test_generation; ++i) {
    earth.next_generation();
  }

  earth.pool_history.save("loop.log", "#");
  std::ofstream outfile;
  outfile.open("out");
  if (outfile.is_open()) {
    earth.dump(outfile);
    outfile.close();
  }
  outfile.open("history");
  if (outfile.is_open()) {
    earth.dump_history(outfile);
    outfile.close();
  }
  earth.get_best().dump(std::cout);
}
