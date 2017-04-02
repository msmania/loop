#include <random>
#include "global.hpp"
#include "gp.hpp"

template <class T>
gp::rng_base<T>::rng_base(T def) : default_value(def) {}

template <class T>
T gp::rng_base<T>::next() {
  return default_value;
}

gp::rng_real::rng_real(unsigned int seed)
  : rng_base(.0), generator(seed), distribution() {}

double gp::rng_real::next() {
  return distribution(generator);
}

gp::rng_int_norm::rng_int_norm(unsigned int seed, double mean, double sd)
  : rng_base(0), generator(seed), distribution(mean, sd) {}

int gp::rng_int_norm::next() {
  return distribution(generator);
}

gp::rng_base<double> gp::biological_parameters::static_ratio_generator(.0);
gp::rng_base<int> gp::biological_parameters::static_int_generator(0);

gp::chromosome::chromosome() : data(), mutation_records(), is_recording(false) {}

gp::chromosome::chromosome(int size, base_type initial_value)
  : data(size, initial_value), mutation_records(), is_recording(false) {}

gp::chromosome::chromosome(const chromosome &original)
  : data(original.data),
    mutation_records(original.mutation_records),
    is_recording(original.is_recording) {}

const chromosome_type &gp::chromosome::raw() const {
  return data;
}

int gp::chromosome::size() const {
  return data.size();
}

void gp::chromosome::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
}

chromosome_type gp::chromosome::export_array() const {
  // fine with exporting zero-length data into a single-item array
  chromosome_type exported((static_cast<int>(data.size()) - 1) / 2 + 1, 0);
  if (BASE_BITS == 4) {
    auto it_src = data.begin();
    auto it_dst = exported.begin();
    for (; it_src < data.end(); it_src += 2)
      *(it_dst++) = ((*it_src) << 4) | (*(it_src + 1));
  }
  return exported;
}

gp::chromosome *gp::chromosome::clone(const biological_parameters &params) const {
  chromosome *cloned = new chromosome();
  if (cloned) {
    cloned->data = data; // simply copying the vector first
    cloned->is_recording = is_recording;
    int n = static_cast<int>(params.mutation_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_bitflip(params.ratio_generator->next());
    }
    n = static_cast<int>(params.inversion_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_inversion(params.ratio_generator->next(),
                               params.inversion_range_generator->next());
    }
    n = static_cast<int>(params.duplication_ratio_per_base * data.size());
    for (int i = 0; i < n; ++i) {
      cloned->mutate_duplication(params.ratio_generator->next(),
                                 params.duplication_range_generator->next(),
                                 params.duplication_repeatcount_generator->next());
    }
    n = static_cast<int>(params.deletion_ratio_per_base * data.size());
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
  if (is_recording)
    mutation_records.push_back({MUTATION_TYPE_BITSWAP, pos, 0, 0});
  bitpos bitpos;
  if (bitpos::locate(pos, data.size(), bitpos).is_valid()) {
    data[bitpos.index] ^= (1 << bitpos.bit);
  }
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

gp::cell::cell() : chromos(), generation(0), is_recording(false), fitness(.0) {}

gp::cell::cell(const cell &original)
  : chromos(original.chromos.size(), nullptr),
    generation(original.generation),
    is_recording(original.is_recording),
    fitness(original.fitness) {
  for (size_t i = 0; i < chromos.size(); ++i) {
    chromos[i] = new chromosome(*original.chromos[i]);
  }
}

gp::cell::cell(std::vector<int> chromo_struct)
  : chromos(chromo_struct.size(), nullptr),
    generation(0),
    is_recording(false),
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

gp::cell *gp::cell::clone(const biological_parameters &params) const {
  cell *cloned = new cell();
  if (cloned) {
    cloned->generation = generation + 1;
    cloned->is_recording = is_recording;
    cloned->fitness = fitness;
    cloned->chromos.resize(chromos.size());
    for (size_t i = 0; i < chromos.size(); ++i) {
      cloned->chromos[i] = chromos[i]->clone(params);
    }
  }
  return cloned;
}

void gp::cell::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
  for (auto &it : chromos) {
    if (it)
      it->start_recording(stop_if_false);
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

int gp::cell::spawn(const cell &mate,
                    const biological_parameters &params,
                    cell *&child1,
                    cell *&child2) const {
  child1 = child2 = nullptr;
  if (chromos.size() != mate.chromos.size())
    return 0;

  cell *clone1 = clone(params);
  cell *clone2 = mate.clone(params);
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
        chromo1.mutate_single_crossover(params.ratio_generator->next(),
                                        chromo2,
                                        params.ratio_generator->next());
      }
      n = static_cast<int>(smaller_chromosome_len
                           * params.double_crossover_ratio_per_base);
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

gp::pool::pool(int n, const std::vector<int> &protobiont)
  : cells(n, nullptr), is_recording(false), best(nullptr) {
  for (int i = 0; i < n; ++i) {
    cells[i] = new cell(protobiont);
    cells[i]->update_fitness();
  }
  best = new cell(*cells[0]);
}

gp::pool::~pool() {
  for (auto &p : cells) {
    if (p) {
      delete p;
      p = nullptr;
    }
  }
  delete best;
  best = nullptr;
}

gp::biological_parameters &gp::pool::params() {
  return bp;
}

void gp::pool::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
  for (auto &it : cells) {
    if (it) it->start_recording(stop_if_false);
  }
}

void gp::pool::natural_selection() {
  auto it = cells.begin();
  while (it < cells.end()) {
    double survival_ratio = ((*it)->get_fitness() / best->get_fitness())
                            * bp.selection_rates_per_generation;
    if (survival_ratio < bp.ratio_generator->next()) {
      it = cells.erase(it);
    }
    else
      ++it;
  }
}

void gp::pool::update_best(const cell &new_born) {
  // assuming best is always not nullptr
  if (new_born.get_fitness() > best->get_fitness()) {
    delete best;
    best = new cell(new_born);
  }
}

void gp::pool::next_generation() {
  int num_cells = cells.size();
  int couples = static_cast<int>(bp.coupling_rates_per_generation * num_cells);
  for (int i = 0; i < couples; ++i) {
    int idx1, idx2;
    combination2(num_cells, bp.ratio_generator->next(), idx1, idx2);
    gp::cell *child1, *child2;
    int n = cells[idx1]->spawn(*cells[idx2], bp, child1, child2);
    if (n >= 1) {
      child1->update_fitness();
      cells.push_back(child1);
      update_best(*child1);
    }
    if (n >= 2) {
      child2->update_fitness();
      cells.push_back(child2);
      update_best(*child2);
    }
  }
  natural_selection();
}
