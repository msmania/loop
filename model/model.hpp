#include "../shared/bridge.hpp"

enum neuron_type : base_type {
  ACTION_MOVE = 0x01,
  ACTION_TURN = 0x02,
  ACTION_SEE = 0x04,
  ACTION_SMELL = 0x5,
  ACTION_AMPLIFY = 0x10,
  ACTION_ATTENUATE = 0x20,
  ACTION_NEAR_JMP_IF_GREATER = 0x40,
  ACTION_NEAR_JMP_IF_LESS = 0x41,
  ACTION_FAR_JMP_IF_GREATER = 0x30,
  ACTION_FAR_JMP_IF_LESS = 0x31,
  ACTION_STOP = -1
};

enum ground_type {
  GROUND_NONE = ' ',
  GROUND_WALL = '#',
  GROUND_FOOD = '$',
};

struct external_status {
  int x;
  int y;
  int direction;
};

struct internal_status {
  int energy;
  double working_memory;
};

class ground_2d {
private:
  std::vector<ground_type> pixels;
  int width;

public:
  ground_2d(int width, int height);
  const ground_type &pixel(int x, int y) const;
  ground_type &pixel(int x, int y);
  const std::vector<ground_type> &get_pixels() const;
};

class life;

class field {
private:
  std::map<life*, external_status> lives;
  ground_2d ground;

public:
  field(int width, int height);
  void add(life &life);
  void move(life &life);
  void turn(life &life, int delta);
  double sense(life &life, ground_type target);

  external_status &get_status(life &life);
  ground_2d &get_ground();
};

class life {
private:
  field &world;
  genome_type brain;
  internal_status status;

  int action(genome_type::iterator &chromo,
             chromosome_type::iterator &head);
  static void near_jump_helper(bool jump_if_true,
                               genome_type::iterator &chromo,
                               chromosome_type::iterator &head);
  void far_jump_helper(bool jump_if_true,
                       genome_type::iterator &chromo,
                       chromosome_type::iterator &head);

public:
  life(field &field, int initial_energy, const genome_type &array);
  int survive(int actions_limit);
  const internal_status &get_status() const;
  void hit_wall();
  void take_food();

  external_status &get_external_status();
  internal_status &get_writable_status();
  void replace_genome(const genome_type &new_genome);
  void dump(std::ostream &s) const;
};
