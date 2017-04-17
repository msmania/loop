#include "../shared/bridge.hpp"
#include "log.hpp"

namespace gp {
  struct rng_base {
    double default_value;
    rng_base(double def);
    virtual double next();
    virtual void dump(std::ostream &s) const;
    friend std::ostream& operator<<(std::ostream &s,
                                    const gp::rng_base &rng);
  };

  struct rng_uniform : rng_base {
    std::default_random_engine generator;
    std::uniform_real_distribution<double> distribution;
    rng_uniform();
    rng_uniform(unsigned int seed);
    void reset(unsigned int seed);
    double next();
    void dump(std::ostream &s) const;
  };

  struct rng_norm : rng_base {
    std::default_random_engine generator;
    std::normal_distribution<double> distribution;
    rng_norm();
    rng_norm(unsigned int seed, double mean, double sd);
    void reset(unsigned int seed, double mean, double sd);
    double next();
    void dump(std::ostream &s) const;
  };

  class biological_parameters {
  private:
    static rng_base static_generator;

  protected:
    biological_parameters() {} // protect instantiation

  public:
    // Define generators as pointer as they need to be mutable
    rng_base *ratio_generator = &static_generator;
    rng_base *mutation_ratio_per_base = &static_generator;
    rng_base *deletion_ratio_per_base = &static_generator;
    rng_base *duplication_ratio_per_base = &static_generator;
    rng_base *inversion_ratio_per_base = &static_generator;
    rng_base *single_crossover_ratio_per_base = &static_generator;
    rng_base *double_crossover_ratio_per_base = &static_generator;
    rng_base *coupling_rates_per_generation = &static_generator;
    rng_base *natural_selection_dice = &static_generator;
    rng_base *deletion_range_generator = &static_generator;
    rng_base *duplication_range_generator = &static_generator;
    rng_base *duplication_repeatcount_generator = &static_generator;
    rng_base *inversion_range_generator = &static_generator;
    rng_base *crossover_range_generator = &static_generator;

    double selection_rates_per_generation = .0;
    double fitness_error_margin = .0;

    void dump(std::ostream &s) const;
  };

  struct parameterset_base : biological_parameters {
    // Used as ratio_generator and natural_selection_dice
    rng_uniform uniform_dist;

    rng_norm bitswap_ratio_dist;
    rng_norm deletion_ratio_dist;
    rng_norm duplication_ratio_dist;
    rng_norm inversion_ratio_dist;
    rng_norm sco_ratio_dist;
    rng_norm dco_ratio_dist;
    rng_norm coupling_ratio_dist;
    rng_norm deletion_range_dist;
    rng_norm duplication_range_dist;
    rng_norm duplication_repeatcount_dist;
    rng_norm inversion_range_dist;
    rng_norm crossover_range_dist;

    parameterset_base();
    void init_with_usual_set(int seed);
    void load(std::istream &s);
  };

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

    double (*calculate_fitness)(const genome_type &genome);

    cell(std::string s, double (*calculate_fitness)(const genome_type&));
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
    void update_fitness();
  };

  class pool {
  private:
    std::vector<cell*> cells;
    biological_parameters &bp;
    cell *champion;
    void *plugin_handle;
    double (*calculate_fitness)(const genome_type &genome);

    void natural_selection();
    bool update_champion(const cell &new_born);
    void load_plugin(const char *path);
    void unload_plugin();

  public:
    logger pool_logger;

    pool(int n,
         const std::vector<int> &protobiont,
         biological_parameters &bp,
         const char *plugin_path);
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
