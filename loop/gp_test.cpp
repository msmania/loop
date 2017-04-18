#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <list>
#include <fstream>
#include "gp.hpp"

static const char DEFAULT_CONFIG[] = "loop.cfg";

int gp::chromosome::bits() const {
  return BASE_BITS * data.size();
}

double gp::chromosome::pos(int index) const {
  return (.5 + index) / bits();
}

TEST(config, inout) {
  std::stringstream ss1;
  gp::configuration_set config;
  config.dump(ss1);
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
    "selection_rates_per_generation = 0\n"
    "fitness_error_margin = 0\n"
    "plugin_path = \n"
    "plugin_entrypoint = \n"
    "initial_chromosomes = 0\n"
    "initial_chromosome_size = 0\n"
  );

  ss1.str("unsupported = 0\n"
          "mutation_ratio_per_base = 10\n"
          "deletion_ratio_per_base = 0,-10\n"
          "deletion_range_generator = 1.0e-5, 2\n"
          "duplication_ratio_per_base = 1,3");
  config.load(ss1);
  std::stringstream ss2;
  ss2.str("");
  config.dump(ss2);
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
    "selection_rates_per_generation = 0\n"
    "fitness_error_margin = 0\n"
    "plugin_path = \n"
    "plugin_entrypoint = \n"
    "initial_chromosomes = 0\n"
    "initial_chromosome_size = 0\n"
  );

  std::ifstream infile(DEFAULT_CONFIG);
  EXPECT_EQ(infile.is_open(), true);
  config.load(infile);
  infile.close();
  std::stringstream ss3;
  config.dump(ss3);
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
    "coupling_rates_per_generation = 0.1,0.1\n"
    "selection_rates_per_generation = 1\n"
    "fitness_error_margin = 1e-06\n"
    "plugin_path = bin/libgpmodel.so\n"
    "plugin_entrypoint = get_fitness\n"
    "initial_chromosomes = 2\n"
    "initial_chromosome_size = 16\n"
  );
}

TEST(chromosome, mutate_bitflip) {
  int N = 100;
  const std::vector<char> zeros(N, 0);
  const std::vector<char> ones(N, 0xf);
  gp::chromosome ch(N, 0);
  ch.set_recording_level(LOG_NOISE);
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  ch.set_recording_level(LOG_IMPORTANT);
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(ones));
  for (int i = 0; i < ch.bits(); ++i) {
    ch.mutate_bitflip(ch.pos(i));
  }
  EXPECT_THAT(ch.raw(), testing::ElementsAreArray(zeros));
  ch.set_recording_level(LOG_NOISE);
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

  ch1.set_recording_level(LOG_NOISE);
  ch2.set_recording_level(LOG_NOISE);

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

void gp::chromosome::load(const std::string &s) {
  load(s.begin(), s.size());
}

TEST(chromosome, load) {
  gp::chromosome ch(10, 10);
  ch.set_recording_level(LOG_NOISE);
  ch.mutate_bitflip(0);
  EXPECT_EQ(ch.get_history().size(), 1u);
  ch.load("cafe8");
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0xc, 0xa, 0xf, 0xe, 0x8));
  EXPECT_EQ(ch.get_history().size(), 0u);
  ch.load("Hello!");
  EXPECT_THAT(ch.raw(), testing::ElementsAre(0x0, 0xe, 0x0, 0x0, 0x0, 0x0));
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

TEST(cell, basic) {
  std::stringstream ss;
  gp::cell::reset_counter();
  gp::cell l0(std::vector<int>({3, 1, 0, -4, 4}));
  l0.dump(ss);
  EXPECT_STREQ(ss.str().c_str(), "0,0,0.000000,000|0|||0000\n");

  const int chromo_size = 16;
  gp::cell l1(std::vector<int>({chromo_size, chromo_size}));
  gp::cell l2(std::vector<int>({chromo_size, chromo_size}));
  l1.set_recording_level(LOG_NOISE);
  l2.set_recording_level(LOG_NONE);

  gp::configuration_set config;
  gp::cell *child1, *child2;
  l1.spawn(l2, config, child1, child2);

  ss.str("");
  child2->dump_history(ss, "");
  EXPECT_EQ(ss.str().empty(), true);
  ss.str("");
  child1->dump(ss);
  EXPECT_EQ(strncmp(ss.str().c_str(), "3,1,0.", 6), 0);
  ss.str("");
  child2->dump(ss);
  EXPECT_EQ(strncmp(ss.str().c_str(), "4,1,0.", 6), 0);

  delete child1;
  delete child2;
}

void gp::cell::reset_counter() {
  id_generator = -1;
}

#define ANYFITNESS "[01]\\.[0-9]+"

TEST(cell, load) {
  std::stringstream ss;
  std::vector<int> v;
  gp::cell l(v);
  gp::cell::reset_counter();
  l.load("a,b,c,"
         "DeadBeef|C0ffee|3.141592");
  l.dump(ss);
  EXPECT_THAT(ss.str(),
              testing::MatchesRegex("^0,0,"
                                    ANYFITNESS
                                    ",DEADBEEF\\|C0FFEE\\|30141592\n"));

  l.load("517336,25,1.000000,"
         "7501C40A10010801018140082A05011192C10C00508008501501010208|"
         "8000C4243B5CCC8EB3358CC534C27CE");
  ss.str("");
  l.dump(ss);
  EXPECT_THAT(ss.str(),
              testing::MatchesRegex("^1,25,"
                                    ANYFITNESS
                                    ",7501C40A10010801018140082A05011192C10C00508008501501010208\\|"
                                    "8000C4243B5CCC8EB3358CC534C27CE\n"));

  l.load("a,b,c,d,e,f,g");
  ss.str("");
  l.dump(ss);
  EXPECT_NE(ss.str().find(",D0E0F00\n"), std::string::npos);
  EXPECT_THAT(ss.str(), testing::MatchesRegex("^2,0," ANYFITNESS ",D0E0F00\n"));

  l.load("12345");
  ss.str("");
  l.dump(ss);
  EXPECT_THAT(ss.str(), testing::MatchesRegex("^3,0," ANYFITNESS ",\n"));

  l.load("A,B,C,||||||,123");
  ss.str("");
  l.dump(ss);
  EXPECT_THAT(ss.str(),
              testing::MatchesRegex("^4,0," ANYFITNESS ",\\|\\|\\|\\|\\|\\|0123\n"));
}

const std::vector<gp::cell*> &gp::pool::get_cells() const {
  return cells;
}

TEST(pool, coupling) {
  const char TEST_FILE_POOL[] = "TEST_pool_coupling";
  const char TEST_FILE_HISTORY[] = "TEST_pool_coupling_history";
  const unsigned int test_generation = 10;
  gp::configuration_set config;

  std::ifstream infile(DEFAULT_CONFIG);
  EXPECT_EQ(infile.is_open(), true);
  config.load(infile);
  infile.close();

  // Ensure each generation has 2^(N+1)-2 cells
  gp::rng_base coupling_ratio_dist(.5);
  config.coupling_rates_per_generation = &coupling_ratio_dist;

  // Ensure natural selection does not happen
  gp::rng_base always_negative(-0.1);
  config.natural_selection_dice = &always_negative;

  gp::pool pool1(2, config);
  pool1.set_chromosome_recording_level(LOG_INFO);

  // set up callback
  std::list<gplog::new_generation*> events;
  pool1.pool_logger.recording_level = LOG_NOISE;
  pool1.pool_logger.set_callback([&](gplog::record *record) {
    if (dynamic_cast<gplog::new_generation*>(record))
      events.push_back(static_cast<gplog::new_generation*>(record));
  });

  bool updated;
  for (unsigned int i = 0; i < test_generation; ++i) {
    pool1.next_generation(updated);
  }

  EXPECT_EQ(pool1.get_cells().size(), (2u << (test_generation + 1)) - 2);

  EXPECT_EQ(events.size(), test_generation);
  for (auto it : events)
    delete it;
  events.clear();

  std::ofstream outfile(TEST_FILE_HISTORY);
  EXPECT_TRUE(outfile.is_open());
  pool1.dump_history(outfile);
  outfile.close();

  outfile.open(TEST_FILE_POOL);
  EXPECT_TRUE(outfile.is_open());
  pool1.dump(outfile);
  outfile.close();

  // Ensure nothing is selected
  config.selection_rates_per_generation = .0;

  // Revert the dice to the default
  config.natural_selection_dice = &config.uniform_dist;

  gp::pool pool2(2, config);
  for (unsigned int i = 0; i < test_generation; ++i) {
    pool2.next_generation(updated);
  }
  EXPECT_EQ(pool2.get_cells().size(), 0u);

  infile.open(TEST_FILE_POOL);
  EXPECT_TRUE(infile.is_open());
  gp::pool pool3(infile, config);
  infile.close();
  EXPECT_EQ(pool3.get_cells().size(), (2u << (test_generation + 1)) - 2);

  EXPECT_EQ(remove(TEST_FILE_POOL), 0);
  EXPECT_EQ(remove(TEST_FILE_HISTORY), 0);

  // Make sure no selection happens if no plugin is loaded
  config.plugin_path = "";
  gp::pool pool4(2, config);
  for (unsigned int i = 0; i < test_generation; ++i) {
    pool4.next_generation(updated);
  }
  EXPECT_EQ(pool4.get_cells().size(), (2u << (test_generation + 1)) - 2);
}

void gp::pool::add_cell(cell *new_cell) {
  cells.push_back(new_cell);
}

TEST(pool, load) {
  std::stringstream ss1, ss2;
  gp::configuration_set config;
  ss1.str("517331,22,0.250000,beef|c0ffee\n"
          "517333,26,1.000000,bad|data\n"
          "517336,generation,1.000000,888|ABC\n"
          "1234,2.0,1.000000,|ABC\n"
          "5678,-1.0,1.000000,DEF|\n"
          "ABCD,-1.0,1.000000,|\n"
          "1,-1.0,1.000000,a\n"
        );
  gp::cell::reset_counter();
  gp::pool pool(ss1, config);
  pool.dump(ss2);
  EXPECT_THAT(ss2.str().c_str(),
              testing::MatchesRegex("0,22," ANYFITNESS ",BEEF\\|C0FFEE\n"
                                    "1,26," ANYFITNESS ",BAD\\|DA0A\n"
                                    "2,0," ANYFITNESS ",888\\|ABC\n"
                                    "3,2," ANYFITNESS ",\\|ABC\n"
                                    "4,0," ANYFITNESS ",DEF\\|\n"
                                    "5,0," ANYFITNESS ",\\|\n"
                                    "6,0," ANYFITNESS ",A\n"
                                  ));
}

TEST(pool, stat) {
  gp::configuration_set config;
  config.initial_chromosomes = 2;
  config.initial_chromosome_size = 1;
  gp::pool pool(1, config);
  pool.add_cell(new gp::cell(std::vector<int>({2})));

  std::stringstream ss;
  pool.dump_stat(ss);
  EXPECT_THAT(ss.str().c_str(),
              testing::HasSubstr("Avg. Chromosome length = 1.5 1\n"));

  pool.add_cell(new gp::cell(std::vector<int>({4, 2, 4, 4, 4, 10, 10, 10})));
  ss.str("");
  pool.dump_stat(ss);
  EXPECT_THAT(ss.str().c_str(),
              testing::HasSubstr("Avg. Chromosome length = 2.33 1.5 4 4 4 ...\n"));
}
