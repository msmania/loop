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

    virtual void dump(std::ostream &s) const;
  };

  struct configuration_set : biological_parameters {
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

    std::string plugin_path;
    std::string plugin_entrypoint;
    int initial_chromosomes;
    int initial_chromosome_size;

    configuration_set();
    void load(std::istream &s);
    void dump(std::ostream &s) const;
  };
}
