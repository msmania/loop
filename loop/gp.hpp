#include "../shared/bridge.hpp"
#include "log.hpp"
#include "config.hpp"

namespace gp {
  const int BASE_BITS = 4; // base is 4bit type

  class chromosome {
  private:
    chromosome_type data;
    std::list<gplog::record*> mutation_records;
    logger mutation_logger;

  public:
    chromosome(int size, base_type initial_value);
    chromosome(const chromosome &original);
    ~chromosome();
    const chromosome_type &raw() const;
    double pos(int index) const;
    int bits() const;
    int size() const;
    const std::list<gplog::record*> &get_history() const;
    void clear_history();
    void load(const std::string &s);
    void load(std::string::const_iterator s, int length);
    void dump(std::ostream &s) const;
    chromosome *clone(const biological_parameters &params) const;
    void set_recording_level(log_level level);
    chromosome_type export_array() const;

    // https://en.wikipedia.org/wiki/Mutation
    // not implement insertion for now
    void mutate_bitflip(double pos);
    void mutate_inversion(double start, int length);
    void mutate_deletion(double start, int length);
    void mutate_duplication(double start, int length, int repeat_count);
    void mutate_single_crossover(double pos,
                                 chromosome &other,
                                 double other_pos);
    void mutate_double_crossover(double pos,
                                 int range,
                                 chromosome &other,
                                 double other_pos,
                                 int other_range);
  };

  class cell {
  private:
    static int id_generator;
    int id;
    int generation;
    std::vector<chromosome*> chromos;
    double fitness;

    cell(); // exclusively used in clone()
    cell *clone(const biological_parameters &params) const;

  public:
    static void reset_counter();

    cell(std::string s);
    cell(std::vector<int> chromo_struct);
    cell(const cell &original);
    virtual ~cell();
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s, const char *prefix) const;
    void clear_history();
    void load(std::string s);
    void set_recording_level(log_level level);
    double get_fitness() const;
    int get_id() const;
    int total_length() const; // used in pool::update_champion
    void collect_stat(std::vector<std::pair<int, int> > &chromo_sizes) const;
    int get_num_chromosomes() const;

    genome_type genome() const;
    void spawn(const cell &mate,
               const biological_parameters &params,
               cell *&child1,
               cell *&child2) const;
    void update_fitness(double (*calculate_fitness)(const genome_type&));
  };

  class pool {
  private:
    std::vector<cell*> cells;
    configuration_set &config;
    cell *champion;
    void *plugin_handle;
    double (*calculate_fitness)(const genome_type &genome);

    void natural_selection();
    bool update_champion(const cell &new_born);
    void load_plugin();
    void unload_plugin();

  public:
    logger pool_logger;

    pool(int n,
         const std::vector<int> &protobiont,
         configuration_set &config);
    virtual ~pool();
    void load(std::istream &s);
    void add_cell(cell *new_cell);
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s) const;
    void dump_stat(std::ostream &s) const;
    void clear_history();
    void set_chromosome_recording_level(log_level level);
    void next_generation(bool &champion_updated);

    const std::vector<cell*> &get_cells() const;
    const cell &get_champion() const;
  };
}
