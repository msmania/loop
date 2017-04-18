#include <iostream>
#include <iomanip>
#include <cfloat>
#include <random>
#include <list>
#include <map>
#include <functional>
#include <assert.h>
#include "../shared/global.hpp"
#include "gp.hpp"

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

const std::list<gplog::record*> &gp::chromosome::get_history() const {
  return mutation_records;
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

void gp::chromosome::dump(std::ostream &s) const {
  static const char htoc[] = "0123456789ABCDEF";
  for (auto &c : data) {
    s << htoc[c];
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
    fitness(.0) {}

gp::cell::cell(std::string s)
  : id(0),
    generation(0),
    chromos(),
    fitness(.0) {
  load(s);
}

gp::cell::cell(const cell &original)
  : id(original.id),
    generation(original.generation),
    chromos(original.chromos.size(), nullptr),
    fitness(original.fitness) {
  for (size_t i = 0; i < chromos.size(); ++i) {
    chromos[i] = new chromosome(*original.chromos[i]);
  }
}

gp::cell::cell(std::vector<int> chromo_struct)
  : id(++id_generator),
    generation(0),
    chromos(chromo_struct.size(), nullptr),
    fitness(.0) {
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

void gp::cell::dump_history(std::ostream &s, const char *prefix) const {
  for (size_t i = 0; i < chromos.size(); ++i) {
    std::string prefix_str = std::string(prefix) + std::to_string(i) + ',';
    for (auto it : chromos[i]->get_history()) {
      s << prefix_str;
      it->dump(s);
      s << std::endl;
    }
  }
}

gp::cell *gp::cell::clone(const biological_parameters &params) const {
  cell *cloned = new cell();
  if (cloned) {
    cloned->generation = generation + 1;
    cloned->fitness = fitness;
    cloned->chromos.resize(chromos.size());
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
        generation = std::max(std::stoi(s.substr(begin, end - begin)), 0);
      }
      catch (std::exception) {
        generation = 0;
      }
      break;
    }
    begin = end + 1;
  }

  if (end != std::string::npos) {
    while (begin <= s.size()) {
      end = s.find('|', begin);
      if (end == std::string::npos) end = s.size();
      auto p = new chromosome(0, 0);
      p->load(s.begin() + begin, end - begin);
      chromos.push_back(p);
      begin = end + 1;
    }
  }

  id = ++id_generator;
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

gp::pool::pool(int num_cells, configuration_set &config)
  : cells(num_cells, nullptr),
    config(config),
    champion(nullptr),
    plugin_handle(nullptr),
    calculate_fitness(nullptr),
    pool_logger() {
  load_plugin();
  auto proto = std::vector<int>(config.initial_chromosomes,
                                config.initial_chromosome_size);
  for (int i = 0; i < num_cells; ++i) {
    cells[i] = new cell(proto);
    cells[i]->update_fitness(calculate_fitness);
  }
  if (num_cells > 0)
    champion = new cell(*cells[0]);
}

gp::pool::pool(std::istream &s, configuration_set &config)
  : cells(),
    config(config),
    champion(nullptr),
    plugin_handle(nullptr),
    calculate_fitness(nullptr),
    pool_logger() {
  load_plugin();
  for (std::string line; std::getline(s, line); ) {
    cell *p = new cell(line);
    if (p) {
      p->update_fitness(calculate_fitness);
      cells.push_back(p);
      update_champion(*p);
    }
  }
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

const gp::cell &gp::pool::get_champion() const {
  return *champion;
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

void gp::pool::dump_stat(std::ostream &s) const {
  std::vector<std::pair<int, int> > chromo_sizes;
  double fitness_total, fitness_min, fitness_max, chromos_total;
  fitness_total = fitness_max = chromos_total = 0;
  fitness_min = DBL_MAX;

  for (auto it : cells) {
    double fitness = it->get_fitness();
    fitness_total += fitness;
    fitness_min = std::min(fitness_min, fitness);
    fitness_max = std::max(fitness_max, fitness);
    chromos_total += it->get_num_chromosomes();
    it->collect_stat(chromo_sizes);
  }

  s << "N = " << cells.size() << std::endl
    << "Fitness = Min:" << fitness_min
    << " Max:" << fitness_max
    << " Avg:" << fitness_total / cells.size() << std::endl
    << "Avg. # of Chromos = " << std::setprecision(2)
    << 0.01 * std::floor(100.0 * chromos_total / cells.size()) << std::endl
    << "Avg. Chromosome length =";
  const size_t n = std::min(static_cast<size_t>(5u), chromo_sizes.size());
  for (size_t i = 0; i < n; ++i) {
    auto &item = chromo_sizes[i];
    s << ' ' << std::setprecision(3)
      << static_cast<double>(item.first) / item.second;
  }
  if (chromo_sizes.size() > 5)
    s << " ...";
  s << std::endl;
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
                            * config.selection_rates_per_generation;
    if (survival_ratio < config.natural_selection_dice->next()) {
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
        || (fitness_increase > -config.fitness_error_margin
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
    1 + static_cast<int>(config.coupling_rates_per_generation->next() * num_cells);

  for (int i = 0; i < couples; ++i) {
    int idx1, idx2;
    combination2(num_cells, config.ratio_generator->next(), idx1, idx2);

    gp::cell *child1, *child2;
    cells[idx1]->spawn(*cells[idx2], config, child1, child2);

    // Spawn can legitimately fail in case of chromosome mismatch
    if (child1 && child2) {
      pool_logger.log(LOG_INFO, [&]() {
        return new gplog::spawn(cells[idx1]->get_id(),
                                cells[idx2]->get_id(),
                                child1->get_id(),
                                child2->get_id());
      });

      child1->update_fitness(calculate_fitness);
      cells.push_back(child1);
      updated |= update_champion(*child1);

      child2->update_fitness(calculate_fitness);
      cells.push_back(child2);
      updated |= update_champion(*child2);
    }
  }
  natural_selection();
  num_cells = cells.size();
  champion_updated = updated;
  pool_logger.log(LOG_IMPORTANT, [&]() {
    return new gplog::new_generation(num_cells);
  });
}
