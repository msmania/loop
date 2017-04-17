#include <iostream>
#include <random>
#include <list>
#include <map>
#include <functional>
#include <assert.h>
#include "../shared/global.hpp"
#include "gp.hpp"

gp::rng_base::rng_base(double def) : default_value(def) {}

double gp::rng_base::next() {
  return default_value;
}

gp::rng_uniform::rng_uniform()
  : rng_base(.0), generator(), distribution() {}

gp::rng_uniform::rng_uniform(unsigned int seed)
  : rng_base(.0), generator(seed), distribution(0.0, 1.0) {}

void gp::rng_uniform::reset(unsigned int seed) {
  generator.seed(seed);
}

double gp::rng_uniform::next() {
  return distribution(generator);
}

gp::rng_norm::rng_norm()
  : rng_base(.0), generator(), distribution() {}

gp::rng_norm::rng_norm(unsigned int seed, double mean, double sd)
  : rng_base(.0), generator(seed), distribution(mean, sd) {}

void gp::rng_norm::reset(unsigned int seed, double mean, double sd) {
  generator.seed(seed);
  distribution.param(std::normal_distribution<double>::param_type(mean, sd));
}

double gp::rng_norm::next() {
  return distribution(generator);
}

gp::rng_base gp::biological_parameters::static_generator(.0);

gp::parameterset_base::parameterset_base() : biological_parameters() {
  ratio_generator = natural_selection_dice = &uniform_dist;
  mutation_ratio_per_base = &bitswap_ratio_dist;
  deletion_ratio_per_base = &deletion_ratio_dist;
  duplication_ratio_per_base = &duplication_ratio_dist;
  inversion_ratio_per_base = &inversion_ratio_dist;
  single_crossover_ratio_per_base = &sco_ratio_dist;
  double_crossover_ratio_per_base = &dco_ratio_dist;
  coupling_rates_per_generation = &coupling_ratio_dist;
  deletion_range_generator = &deletion_range_dist;
  duplication_range_generator = &duplication_range_dist;
  duplication_repeatcount_generator = &duplication_repeatcount_dist;
  inversion_range_generator = &inversion_range_dist;
  crossover_range_generator = &crossover_range_dist;
}

void gp::parameterset_base::init_with_usual_set(int seed) {
  uniform_dist.reset(seed);
  bitswap_ratio_dist.reset(seed, 1.0 / 8, .1);
  deletion_ratio_dist.reset(seed, 1.0 / 16, .1);
  duplication_ratio_dist.reset(seed, 1.0 / 16, .1);
  inversion_ratio_dist.reset(seed, 1.0 / 32, .1);
  sco_ratio_dist.reset(seed, 1.0 / 32, .1);
  dco_ratio_dist.reset(seed, 1.0 / 64, .1);
  coupling_ratio_dist.reset(seed, .3, .1);
  deletion_range_dist.reset(seed, 6, 2);
  duplication_range_dist.reset(seed, 4, 2);
  duplication_repeatcount_dist.reset(seed, 2, .5);
  inversion_range_dist.reset(seed, 10, 2);
  crossover_range_dist.reset(seed, 4, 2);

  selection_rates_per_generation = 1.0;
  fitness_error_margin = 1.0E-6;
}

void gp::parameterset_base::load(std::istream &s) {
  struct parameter_value {
    enum {INT, DOUBLE, RNG} type;
    union general_field {
      rng_norm parameterset_base::*field_rng;
      double parameterset_base::*field_double;

      // G++ does not handle C99's designated initializer in a nested
      // structure, throwing internal compiler error in reshape_init_class.
      // To workaround that, define the ctors to initialize the inner union.
      // http://stackoverflow.com/questions/21579206/is-this-a-gcc-bug-initializing-structs-with-unions
      // https://gcc.gnu.org/bugzilla/show_bug.cgi?id=59832
      general_field() {}
      general_field(rng_norm parameterset_base::*f) : field_rng(f) {}
      general_field(double parameterset_base::*f) : field_double(f) {}
    } u;
    std::string value;
  };

  static std::map<std::string, parameter_value> defined_parameters = {
    {"seed", {parameter_value::INT}},
    {"selection_rates_per_generation", {parameter_value::DOUBLE, {&parameterset_base::selection_rates_per_generation}}},
    {"fitness_error_margin", {parameter_value::DOUBLE, {&parameterset_base::fitness_error_margin}}},
    {"coupling_rates_per_generation", {parameter_value::RNG, {&parameterset_base::coupling_ratio_dist}}},
    {"mutation_ratio_per_base", {parameter_value::RNG, {&parameterset_base::bitswap_ratio_dist}}},
    {"deletion_ratio_per_base", {parameter_value::RNG, {&parameterset_base::deletion_ratio_dist}}},
    {"deletion_range_generator", {parameter_value::RNG, {&parameterset_base::deletion_range_dist}}},
    {"duplication_ratio_per_base", {parameter_value::RNG, {&parameterset_base::duplication_ratio_dist}}},
    {"duplication_range_generator", {parameter_value::RNG, {&parameterset_base::duplication_range_dist}}},
    {"duplication_repeatcount_generator", {parameter_value::RNG, {&parameterset_base::duplication_repeatcount_dist}}},
    {"inversion_ratio_per_base", {parameter_value::RNG, {&parameterset_base::inversion_ratio_dist}}},
    {"inversion_range_generator", {parameter_value::RNG, {&parameterset_base::inversion_range_dist}}},
    {"single_crossover_ratio_per_base", {parameter_value::RNG, {&parameterset_base::sco_ratio_dist}}},
    {"double_crossover_ratio_per_base", {parameter_value::RNG, {&parameterset_base::dco_ratio_dist}}},
    {"crossover_range_generator", {parameter_value::RNG, {&parameterset_base::crossover_range_dist}}},
  };

  for (auto it : defined_parameters)
    it.second.value = "";

  extract_keyvalues(s, [&](const std::string &key,
                           const std::string &value) {
    auto found = defined_parameters.find(key);
    if (found != defined_parameters.end())
      found->second.value = value;
  });
  int seed;
  try {
    seed = std::stoi(defined_parameters["seed"].value);
  }
  catch (std::exception e) {
    seed = 0;
  }

  uniform_dist.reset(seed);

  std::string a, b;
  double d1, d2;
  for (auto it : defined_parameters) {
    switch (it.second.type) {
    case parameter_value::RNG:
      if (split(it.second.value, ',', a, b)) {
        try {
          d1 = std::stod(a);
          d2 = std::stod(b);
        }
        catch (std::exception e) {
          d1 = d2 = .0;
        }
        (this->*(it.second.u.field_rng)).reset(seed, d1, d2);
      }
      break;
    case parameter_value::DOUBLE:
      try {
        d1 = std::stod(it.second.value);
      }
      catch (std::exception e) {
        d1 = .0;
      }
      (this->*(it.second.u.field_double)) = d1;
      break;
    case parameter_value::INT:
      break;
    default:
      assert(false);
      break;
    }
  }
}

gp::chromosome::chromosome(int size, base_type initial_value)
  : data(size, initial_value), mutation_records(), mutation_logger() {}

gp::chromosome::chromosome(const chromosome &original)
  : data(original.data),
    mutation_records(),
    mutation_logger() {
  // not copying mutation records for better performance and memory usage
  set_recording_level(original.mutation_logger.recording_level);
}

gp::chromosome::~chromosome() {
  clear_history();
}

const chromosome_type &gp::chromosome::raw() const {
  return data;
}

int gp::chromosome::size() const {
  return data.size();
}

void gp::chromosome::set_recording_level(log_level level) {
  if (level == LOG_NONE) {
    mutation_logger.set_callback(nullptr);
  }
  else {
    mutation_logger.recording_level = level;
    mutation_logger.set_callback([&](gplog::record *new_record) {
      this->mutation_records.push_back(new_record);
    });
  }
}

void gp::chromosome::load(std::string::const_iterator s, int length) {
  clear_history();
  data.resize(0);
  data.resize(length);

  assert(BASE_BITS == 4);
  for (int i = 0; i < length; ++i, ++s) {
    data[i] = (*s >= '0' && *s <= '9') ? (*s - '0') :
              (*s >= 'a' && *s <= 'f') ? (*s - 'a' + 10) :
              (*s >= 'A' && *s <= 'F') ? (*s - 'A' + 10) : 0;
  }
}

void gp::chromosome::clear_history() {
  for (auto it : mutation_records)
    delete it;
  mutation_records.clear();
}

chromosome_type gp::chromosome::export_array() const {
  // fine with exporting zero-length data into a single-item array
  chromosome_type exported((static_cast<int>(data.size()) - 1) / 2 + 1, 0);

  // Need to update the below logic when BASE_BITS is changed
  assert(BASE_BITS == 4);

  int idx = 0;
  auto it_dst = exported.begin();
  for (; idx < static_cast<int>(data.size()) - 1; idx += 2)
    *(it_dst++) = (data[idx] << 4) | data[idx + 1];
  if (data.size() % 2)
    *(it_dst) = data[idx] << 4;

  return exported;
}

gp::chromosome *gp::chromosome::clone(const biological_parameters &params) const {
  chromosome *cloned = new chromosome(*this);
  if (cloned) {
    int n = static_cast<int>(params.mutation_ratio_per_base->next() * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_bitflip(params.ratio_generator->next());
    }
    n = static_cast<int>(params.inversion_ratio_per_base->next() * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_inversion(params.ratio_generator->next(),
                               params.inversion_range_generator->next());
    }
    n = static_cast<int>(params.duplication_ratio_per_base->next() * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_duplication(params.ratio_generator->next(),
                                 params.duplication_range_generator->next(),
                                 params.duplication_repeatcount_generator->next());
    }
    n = static_cast<int>(params.deletion_ratio_per_base->next() * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_deletion(params.ratio_generator->next(),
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
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation{MUTATION_TYPE_BITSWAP, pos, 0, 0};
  });
  bitpos bitpos;
  if (bitpos::locate(pos, data.size(), bitpos).is_valid()) {
    data[bitpos.index] ^= (1 << bitpos.bit);
  }
}

void gp::chromosome::mutate_inversion(double start, int length) {
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation{MUTATION_TYPE_INVERSION, start, length, 0};
  });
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

void gp::chromosome::mutate_deletion(double start, int length) {
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_DELETION, start, length, 0);
  });
  bitpos pos1, pos2;
  if (length > 0
      && bitpos::locate(start, data.size(), pos1).is_valid()
      && pos1.shift(length, data.size(), pos2).is_valid()) {
    data.erase(data.begin() + pos1.index,
               data.begin() + pos2.index);
  }
}

void gp::chromosome::mutate_duplication(double start,
                                        int length,
                                        int repeat_count) {
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_DUPLICATION,
                               start,
                               length,
                               repeat_count);
  });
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

void gp::chromosome::mutate_single_crossover(double pos,
                                             chromosome &other,
                                             double other_pos) {
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_SINGLE_CROSSOVER, pos, 0, 0);
  });
  other.mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_SINGLE_CROSSOVER, other_pos, 0, 0);
  });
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

void gp::chromosome::mutate_double_crossover(double pos,
                                             int range,
                                             chromosome &other,
                                             double other_pos,
                                             int other_range) {
  mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_DOUBLE_CROSSOVER, pos, range, 0);
  });
  other.mutation_logger.log(LOG_INFO, [&]() {
    return new gplog::mutation(MUTATION_TYPE_DOUBLE_CROSSOVER,
                               other_pos,
                               other_range,
                               0);
  });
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

int gp::cell::id_generator = -1;

gp::cell::cell()
  : id(++id_generator),
    generation(0),
    chromos(),
    fitness(.0),
    calculate_fitness(nullptr) {}

gp::cell::cell(std::string s, double (*calculate_fitness)(const genome_type&))
  : id(0),
    generation(0),
    chromos(),
    fitness(.0),
    calculate_fitness(calculate_fitness) {
  load(s);
}

gp::cell::cell(const cell &original)
  : id(original.id),
    generation(original.generation),
    chromos(original.chromos.size(), nullptr),
    fitness(original.fitness),
    calculate_fitness(original.calculate_fitness) {
  for (size_t i = 0; i < chromos.size(); ++i) {
    chromos[i] = new chromosome(*original.chromos[i]);
  }
}

gp::cell::cell(std::vector<int> chromo_struct)
  : id(++id_generator),
    generation(0),
    chromos(chromo_struct.size(), nullptr),
    fitness(.0),
    calculate_fitness(nullptr) {
  for (size_t i = 0; i < chromos.size(); ++i) {
    if (chromo_struct[i] > 0) {
      chromos[i] = new chromosome(chromo_struct[i], 0);
    }
  }
}

gp::cell::~cell() {
  for (auto &p : chromos)
    delete p;
}

gp::cell *gp::cell::clone(const biological_parameters &params) const {
  cell *cloned = new cell();
  if (cloned) {
    cloned->generation = generation + 1;
    cloned->fitness = fitness;
    cloned->chromos.resize(chromos.size());
    cloned->calculate_fitness = calculate_fitness;
    for (size_t i = 0; i < chromos.size(); ++i) {
      cloned->chromos[i] = chromos[i]->clone(params);
    }
  }
  return cloned;
}

// <id>,<generation>,<fitness>,<chromosome1>|<chromosome2>|...
void gp::cell::load(std::string s) {
  for (auto p : chromos)
    delete p;
  chromos.resize(0);
  clear_history();

  enum token_type : int {
    token_id = 0,
    token_generation,
    token_fitness,
    token_chromosomes,
  };

  size_t begin, end;
  int i;
  for (i = 0, begin = 0;
       begin < s.size()
       && i < token_type::token_chromosomes
       && end != std::string::npos; ++i) {
    end = s.find(',', begin);
    switch (i) {
    case token_type::token_id:
    case token_type::token_fitness:
      // Ignore data in the string as we assign a new value later
      break;
    case token_type::token_generation:
      try {
        generation = std::stod(s.substr(begin, end - begin));
      }
      catch (std::exception) {
        generation = 0;
      }
      break;
    }
    begin = end + 1;
  }

  while (begin < s.size() && end != std::string::npos) {
    end = s.find('|', begin);
    if (end == std::string::npos) end = s.size();
    auto p = new chromosome(0, 0);
    p->load(s.begin() + begin, end - begin);
    chromos.push_back(p);
    begin = end + 1;
  }

  id = ++id_generator;
  update_fitness();
}

void gp::cell::clear_history() {
  for (auto it : chromos)
    it->clear_history();
}

void gp::cell::set_recording_level(log_level level) {
  for (auto &it : chromos) {
    it->set_recording_level(level);
  }
}

int gp::cell::get_id() const {
  return id;
}

int gp::cell::total_length() const {
  int size = 0;
  for (auto &it : chromos) {
    size += it->size();
  }
  return size;
}

int gp::cell::get_num_chromosomes() const {
  return chromos.size();
}

void gp::cell::collect_stat(std::vector<std::pair<int, int> > &chromo_sizes) const {
  if (chromo_sizes.size() < chromos.size())
    chromo_sizes.resize(chromos.size());
  for (unsigned int i = 0; i < chromos.size(); ++i) {
    chromo_sizes[i].first += chromos[i]->size();
    ++chromo_sizes[i].second;
  }
}

double gp::cell::get_fitness() const {
  return fitness;
}

genome_type gp::cell::genome() const {
  genome_type g(chromos.size());
  for (unsigned int i = 0; i < chromos.size(); ++i)
    g[i] = chromos[i]->export_array();
  return g;
}

void gp::cell::spawn(const cell &mate,
                     const biological_parameters &params,
                     cell *&child1,
                     cell *&child2) const {
  child1 = child2 = nullptr;
  if (chromos.size() != mate.chromos.size())
    return;

  cell *clone1 = clone(params);
  cell *clone2 = mate.clone(params);
  for (unsigned int i = 0; i < chromos.size(); ++i) {
    // assuming all chromosomes are not nullptr
    chromosome &chromo1 = *clone1->chromos[i];
    chromosome &chromo2 = *clone2->chromos[i];
    int smaller_chromosome_len = std::min(chromo1.size(),
                                          chromo2.size());
    int n = static_cast<int>(params.single_crossover_ratio_per_base->next()
                             * smaller_chromosome_len);
    for (int j = 0; j < n; ++j) {
      chromo1.mutate_single_crossover(params.ratio_generator->next(),
                                      chromo2,
                                      params.ratio_generator->next());
    }
    n = static_cast<int>(params.double_crossover_ratio_per_base->next()
                         * smaller_chromosome_len);
    for (int j = 0; j < n; ++j) {
      chromo1.mutate_double_crossover(params.ratio_generator->next(),
                                      params.crossover_range_generator->next(),
                                      chromo2,
                                      params.ratio_generator->next(),
                                      params.crossover_range_generator->next());
    }
  }
  child1 = clone1;
  child2 = clone2;
}

gp::pool::pool(int n,
               const std::vector<int> &protobiont,
               biological_parameters &bp,
               const char *plugin_path)
  : cells(n, nullptr),
    bp(bp),
    champion(nullptr),
    plugin_handle(nullptr),
    calculate_fitness(nullptr),
    pool_logger() {
  load_plugin(plugin_path);
  for (int i = 0; i < n; ++i) {
    cells[i] = new cell(protobiont);
    cells[i]->calculate_fitness = calculate_fitness;
    cells[i]->update_fitness();
  }
  if (n > 0)
    champion = new cell(*cells[0]);
}

gp::pool::~pool() {
  for (auto p : cells) {
    if (p)
      delete p;
  }
  cells.clear();
  if (champion)
    delete champion;
  champion = nullptr;
  unload_plugin();
}

void gp::pool::load(std::istream &s) {
  clear_history();
  for (auto p : cells) {
    if (p)
      delete p;
  }
  cells.resize(0);
  delete champion;
  champion = nullptr;

  for (std::string line; std::getline(s, line); ) {
    cell *p = new cell(line, calculate_fitness);
    if (p) {
      cells.push_back(p);
      update_champion(*p);
    }
  }
}

void gp::pool::clear_history() {
  for (auto it : cells)
    it->clear_history();
}

void gp::pool::set_chromosome_recording_level(log_level level) {
  for (auto &it : cells) {
    it->set_recording_level(level);
  }
}

void gp::pool::natural_selection() {
  for (auto it = cells.begin(); it < cells.end();) {
    // If the fitness score of champion data is zero, survival_ratio will be
    // nan, resulting in no selection irrespective of natural_selection_dice.
    double survival_ratio = ((*it)->get_fitness() / champion->get_fitness())
                            * bp.selection_rates_per_generation;
    if (survival_ratio < bp.natural_selection_dice->next()) {
      pool_logger.log(LOG_DEBUG, [&]() {
        return new gplog::removed((*it)->get_id(), survival_ratio);
      });
      it = cells.erase(it);
    }
    else
      ++it;
  }
}

bool gp::pool::update_champion(const cell &new_born) {
  cell *new_champion = nullptr;
  if (!champion)
    new_champion = new cell(new_born);
  else {
    double fitness_increase = new_born.get_fitness() - champion->get_fitness();
    if (fitness_increase > .0
        || (fitness_increase > -bp.fitness_error_margin
            && new_born.total_length() < champion->total_length())) {
      delete champion;
      new_champion = new cell(new_born);
    }
  }

  if (new_champion) {
    champion = new_champion;
    pool_logger.log(LOG_IMPORTANT, [&]() {
      return new gplog::update_champion(champion->get_id(),
                                        champion->total_length(),
                                        champion->get_fitness());
    });
  }
  return (new_champion != nullptr);
}

void gp::pool::next_generation(bool &champion_updated) {
  champion_updated = false;
  bool updated = false;
  int num_cells = cells.size();

  // Make sure at least one pair is coupled to proceed.
  // Simply +1 instead of using std::max for better performance
  int couples =
    1 + static_cast<int>(bp.coupling_rates_per_generation->next() * num_cells);

  for (int i = 0; i < couples; ++i) {
    int idx1, idx2;
    combination2(num_cells, bp.ratio_generator->next(), idx1, idx2);

    gp::cell *child1, *child2;
    cells[idx1]->spawn(*cells[idx2], bp, child1, child2);

    pool_logger.log(LOG_INFO, [&]() {
      return new gplog::spawn(cells[idx1]->get_id(),
                              cells[idx2]->get_id(),
                              child1->get_id(),
                              child2->get_id());
    });

    child1->update_fitness();
    cells.push_back(child1);
    updated |= update_champion(*child1);

    child2->update_fitness();
    cells.push_back(child2);
    updated |= update_champion(*child2);
  }
  natural_selection();
  num_cells = cells.size();
  champion_updated = updated;
  pool_logger.log(LOG_IMPORTANT, [&]() {
    return new gplog::new_generation(num_cells);
  });
}
