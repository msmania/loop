#include "bridge.hpp"
#include "log.hpp"

namespace gp {
  template <class T>
  struct rng_base {
    T default_value;
    rng_base(T def) : default_value(def) {}
    virtual T next() {
      return default_value;
    }
    virtual void dump(std::ostream &s) const {
      s << default_value;
    }

    template <class TT>
    friend std::ostream& operator<<(std::ostream &s,
                                    const gp::rng_base<TT> &rng);
  };

  struct rng_real_uniform : rng_base<double> {
    std::default_random_engine generator;
    std::uniform_real_distribution<double> distribution;
    rng_real_uniform();
    rng_real_uniform(unsigned int seed);
    void reset(unsigned int seed);
    double next();
    void dump(std::ostream &s) const;
  };

  struct rng_real_norm : rng_base<double> {
    std::default_random_engine generator;
    std::normal_distribution<double> distribution;
    rng_real_norm();
    rng_real_norm(unsigned int seed, double mean, double sd);
    void reset(unsigned int seed, double mean, double sd);
    double next();
    void dump(std::ostream &s) const;
  };

  struct rng_int_norm : rng_base<int> {
    rng_real_norm generator;
    rng_int_norm();
    rng_int_norm(unsigned int seed, double mean, double sd);
    void reset(unsigned int seed, double mean, double sd);
    int next();
    void dump(std::ostream &s) const;
  };

  const int BASE_BITS = 4; // base is 4bit type

  class biological_parameters {
  private:
    static rng_base<double> static_ratio_generator;
    static rng_base<int> static_int_generator;

  protected:
    biological_parameters() {} // protect instantiation

  public:
    // Define generators as pointer as they need to be mutable
    rng_base<double> *ratio_generator = &static_ratio_generator;
    rng_base<double> *mutation_ratio_per_base = &static_ratio_generator;
    rng_base<double> *deletion_ratio_per_base = &static_ratio_generator;
    rng_base<double> *duplication_ratio_per_base = &static_ratio_generator;
    rng_base<double> *inversion_ratio_per_base = &static_ratio_generator;
    rng_base<double> *single_crossover_ratio_per_base = &static_ratio_generator;
    rng_base<double> *double_crossover_ratio_per_base = &static_ratio_generator;
    rng_base<double> *coupling_rates_per_generation = &static_ratio_generator;
    rng_base<double> *natural_selection_dice = &static_ratio_generator;
    rng_base<int> *deletion_range_generator = &static_int_generator;
    rng_base<int> *duplication_range_generator = &static_int_generator;
    rng_base<int> *duplication_repeatcount_generator = &static_int_generator;
    rng_base<int> *inversion_range_generator = &static_int_generator;
    rng_base<int> *crossover_range_generator = &static_int_generator;

    double selection_rates_per_generation = .0;
    double fitness_error_margin = .0;

    void dump(std::ostream &s) const;
  };

  struct parameterset_base : biological_parameters {
    rng_real_uniform uniform_dist;
    rng_real_norm bitswap_ratio_dist;
    rng_real_norm deletion_ratio_dist;
    rng_real_norm duplication_ratio_dist;
    rng_real_norm inversion_ratio_dist;
    rng_real_norm sco_ratio_dist;
    rng_real_norm dco_ratio_dist;
    rng_real_norm coupling_ratio_dist;
    rng_int_norm deletion_range_dist;
    rng_int_norm duplication_range_dist;
    rng_int_norm duplication_repeatcount_dist;
    rng_int_norm inversion_range_dist;
    rng_int_norm crossover_range_dist;

    parameterset_base();
    void init_with_usual_set(int seed);
    bool load(std::istream &s);
  };

  class chromosome {
  private:
    chromosome_type data;
    logger mutation_records;

  public:
    chromosome(int size, base_type initial_value);
    chromosome(const chromosome &original);
    const chromosome_type &raw() const;
    double pos(int index) const;
    int bits() const;
    int size() const;
    const logger &get_history() const;
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s, char delim) const;
    chromosome *clone(const biological_parameters &params) const;
    log_level &recording_level();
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
    cell(std::vector<int> chromo_struct);
    cell(const cell &original);
    virtual ~cell();
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s, const char *prefix) const;
    void set_recording_level(log_level level);
    double get_fitness() const;
    int get_id() const;
    int size() const;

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
    int current_generation;

    void natural_selection();
    void update_champion(const cell &new_born);

  public:
    logger pool_history;

    pool(int n,
         const std::vector<int> &protobiont,
         biological_parameters &bp);
    virtual ~pool();
    void dump(std::ostream &s) const;
    void dump_history(std::ostream &s) const;
    void set_recording_level(log_level level);
    int get_generation() const;
    void next_generation();

    const std::vector<cell*> &get_cells() const;
    const cell &get_best() const;
  };
}
