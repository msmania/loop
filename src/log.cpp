#include <iostream>
#include <iomanip>
#include <fstream>
#include <list>
#include <functional>
#include "log.hpp"

logger global_logger;

gplog::record::~record() {}

gplog::new_generation::new_generation(int n) : n(n) {}

void gplog::new_generation::dump(std::ostream &s) const {
  s << "new generation (N=" << n << ")";
}

gplog::record *gplog::new_generation::clone() const {
  return new new_generation(*this);
}

gplog::spawn::spawn(int parent1, int parent2, int child1, int child2)
: parent1(parent1),
  parent2(parent2),
  child1(child1),
  child2(child2) {}


gplog::record *gplog::spawn::clone() const {
  return new spawn(*this);
}

void gplog::spawn::dump(std::ostream &s) const {
  s << "spawn (" << parent1 << ", " << parent2
    << ") -> (" << child1 << ", " << child2 << ")";
}

gplog::update_champion::update_champion(int id, double fitness)
  : id(id), fitness(fitness) {}

gplog::record *gplog::update_champion::clone() const {
  return new update_champion(*this);
}

void gplog::update_champion::dump(std::ostream &s) const {
  s << "new champion (id=" << id << ": "
    << std::fixed << std::setw(8) << std::setprecision(6) << fitness
    << ")";
}

gplog::mutation::mutation(mutation_type type,
                          double pos,
                          int range,
                          int repeat_count)
  : type(type), pos(pos), range(range), repeat_count(repeat_count) {}

void gplog::mutation::dump(std::ostream &s) const {
  s << type
    << ':' << std::fixed << std::setw(8) << std::setprecision(6) << pos
    << ':' << range
    << ':' << repeat_count;
}

gplog::record *gplog::mutation::clone() const {
  return new mutation(*this);
}

logger::logger() : is_recording(false) {}

logger::logger(const logger &original)
  : is_recording(original.is_recording) {
  for (auto it : original.records) {
    records.push_back(it->clone());
  }
}

logger::~logger() {
  for (auto it : records)
    delete it;
}

const unsigned int logger::size() const {
  return records.size();
}

void logger::start_recording(bool stop_if_false) {
  is_recording = stop_if_false;
}

void logger::clear_records() {
  for (auto it : records)
    delete it;
  records.clear();
}

void logger::log(const std::function<gplog::record*()> &generator) {
  if (is_recording)
    records.push_back(generator());
}

void logger::save(const char *filename, const char *prefix_per_line) const {
  std::ofstream outfile(filename);
  if (outfile.is_open()) {
    dump(outfile, prefix_per_line);
    outfile.close();
  }
}

void logger::dump(std::ostream &s, const char *prefix_per_line) const {
  for (auto it : records) {
    s << prefix_per_line;
    it->dump(s);
    s << std::endl;
  }
}
