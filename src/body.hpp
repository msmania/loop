enum neuron_type : signed char {
  ACTION_MOVE  = 0x01,
  ACTION_TURN  = 0x02,
  ACTION_SENSE = 0x03,

  ACTION_AMPLIFY   = 0x10,
  ACTION_ATTENUATE = 0x11,

  ACTION_NEAR_JMP_IF_GREATER = 0x20,
  ACTION_NEAR_JMP_IF_LESS = 0x21,

  ACTION_FAR_JMP_IF_GREATER = 0x30,
  ACTION_FAR_JMP_IF_LESS = 0x31,

  ACTION_STOP   = -1
};

enum ground_type : signed char {
  GROUND_NONE = ' ',
  GROUND_WALL = '#',
};

struct external_status {
  int x;
  int y;
  int direction;
};

struct internal_status {
  double working_memory;
};

class ground_2d {
private:
  std::vector<ground_type> pixels;
  int width;

public:
  ground_2d(int width, int height);
  ground_type get(int x, int y) const;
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
  void turn(life &life, neuron_type delta);
  double sense(life &life);

  const external_status &get_status(life &life);
  external_status &get_writable_status(life &life);
};

typedef std::vector<neuron_type> chromosome_type;

class life {
private:
  field &world;
  std::vector<chromosome_type> brain;
  internal_status status;

  int action(std::vector<chromosome_type>::iterator &chromo,
             std::vector<neuron_type>::iterator &args);
  void far_jump_safely(std::vector<chromosome_type>::iterator &chromo,
                       std::vector<neuron_type>::iterator &args);

public:
  life(field &field,
       const std::vector<chromosome_type> &array);
  int survive(int energy);
  void hit_wall();

  const internal_status &get_status() const;
  internal_status &get_status();
  void replace_brain(const std::vector<chromosome_type> &new_brain);
};
