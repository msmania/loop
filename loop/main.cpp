#include <readline/readline.h>
#include <readline/history.h>
#include <signal.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <list>
#include <random>
#include <functional>
#include "gp.hpp"

class signal_hook {
private:
  static const int SIGMAX = 32;
  static bool signal_received[SIGMAX];

  static void signal_handler(int sig) {
    signal_received[sig] = true;
    putchar('\n');
  }

  int signal;
  struct sigaction old_actions;

public:
  static void reset_flag(int sig) {
    signal_received[sig] = false;
  }

  static bool is_received(int sig) {
    return signal_received[sig];
  }

  signal_hook(int sig) : signal(sig), old_actions() {
    if (signal >= 0 || signal < SIGMAX) {
      reset_flag(sig);
      struct sigaction sa = {};
      sa.sa_handler = signal_handler;
      sigaction(signal, &sa, &old_actions);
    }
  }

  ~signal_hook() {
    sigaction(signal, &old_actions, NULL);
  }
};

bool signal_hook::signal_received[];

class interactive_session {
private:
  static void show_commands() {
    std::cout
      << "Session:" << std::endl
      << " 0    - create a new session from scratch" << std::endl
      << " l    - create a new session from file" << std::endl
      << " 1    - take one more generation forward" << std::endl
      << " c    - continue the current session" << std::endl
      << " q    - terminate the current session" << std::endl
      << std::endl
      << "Status:" << std::endl
      << " p    - print parameters" << std::endl
      << " lp   - load parameters" << std::endl
      << " s    - print status" << std::endl
      << " ch   - clear history" << std::endl
      << " w    - write snapshot" << std::endl
      << " v    - verbose mode" << std::endl
      << std::endl
      << "Misc:" << std::endl
      << " ^D   - exit from program" << std::endl
      << " ?    - print help" << std::endl
      << std::endl
      << "Notes:" << std::endl
      << " You can come back to this prompt by pressing ^C while processing."
        << std::endl
      << std::endl;
  }

  gp::pool *pool;
  gp::parameterset_base bp;
  log_level active_level;
  log_level new_level;
  int processed_generation;

  void create_session(const char *filename) {
    if (pool) {
      std::cout << "Quit the active session before starting a new one."
                << std::endl;
      return;
    }
    const int initial_cells = 2;
    const int chromo_size = 16;

    if (!filename) {
      pool = new gp::pool(initial_cells,
                          {chromo_size, chromo_size},
                          bp,
                          "libgpmodel.so");
      std::cout << "Created a new session" << std::endl;
    }
    else {
      std::ifstream infile(filename);
      if (infile.is_open()) {
        pool = new gp::pool(0, {}, bp, "libgpmodel.so");
        pool->load(infile);
        infile.close();
        std::cout << "Loaded `" << filename << '`' << std::endl;
      }
      else {
        std::cout << "Failed to open `" << filename << '`' << std::endl;
      }
    }

    pool->pool_logger.recording_level = LOG_IMPORTANT;
    pool->pool_logger.set_callback([](gplog::record *record) {
      record->dump(std::cout);
      std::cout << std::endl;
    });
    processed_generation = 0;
  }

  void run(int steps) {
    if (active_level != new_level) {
      active_level = new_level;
      pool->set_chromosome_recording_level(active_level);
    }

    bool updated;
    signal_hook hook(SIGINT);
    for (int i = 0; i < steps; ++i) {
      ++processed_generation;
      pool->next_generation(updated);
      if (updated)
        break;
      if (signal_hook::is_received(SIGINT)) {
        signal_hook::reset_flag(SIGINT);
        break;
      }
    }
    std::cout << "Current generation: " << processed_generation << std::endl;
  }

  void load_parameters() {
    const char config_file[] = "loop.cfg";
    std::ifstream infile(config_file);
    if (infile.is_open()) {
      bp.load(infile);
      infile.close();
      std::cout << "Loaded " << config_file << std::endl;
    }
    else
      std::cout << "Failed to open `" << config_file << '`' << std::endl;
  }

  void write_snapshot() {
    const char snapshot_file[] = "snapshot";
    const char history_file[] = "history";

    std::ofstream outfile(snapshot_file);
    if (outfile.is_open()) {
      pool->dump(outfile);
      outfile.close();
      std::cout << "--> " << snapshot_file << std::endl;
    }
    else
      std::cout << "Failed to open `" << snapshot_file << '`' << std::endl;

    outfile.open(history_file);
    if (outfile.is_open()) {
      pool->dump_history(outfile);
      outfile.close();
      std::cout << "--> " << history_file << std::endl;
    }
    else
      std::cout << "Failed to open `" << snapshot_file << '`' << std::endl;
  }

  int dispatch_command(const char *command) {
    int quit_if_nonzero = 0;

    if (strcmp(command, "0") == 0) {
      create_session(nullptr);
    }
    else if (strcmp(command, "l") == 0) {
      create_session("snapshot");
    }
    else if (strcmp(command, "c") == 0) {
      run(1000);
    }
    else if (strcmp(command, "1") == 0) {
      run(1);
    }
    else if (strcmp(command, "q") == 0) {
      if (pool) {
        delete pool;
        pool = nullptr;
        std::cout << "Terminated the session." << std::endl;
      }
      else {
        std::cout << "No active session." << std::endl;
      }
    }
    else if (strcmp(command, "s") == 0) {
      if (pool) {
        std::cout << "Best Individual:" << std::endl;
        pool->get_champion().dump(std::cout);
        std::cout << "Pool:" << std::endl;
        pool->dump_stat(std::cout);
      }
      else {
        std::cout << "No active session." << std::endl;
      }
    }
    else if (strcmp(command, "p") == 0) {
      std::cout << "Biological Parameters:" << std::endl;
      bp.dump(std::cout);
    }
    else if (strcmp(command, "lp") == 0) {
      load_parameters();
    }
    else if (strcmp(command, "w") == 0) {
      write_snapshot();
    }
    else if (strcmp(command, "v") == 0) {
      if (new_level == LOG_NONE) {
        new_level = LOG_NOISE;
        std::cout << "Verbose: ON" << std::endl;
      }
      else {
        new_level = LOG_NONE;
        std::cout << "Verbose: OFF" << std::endl;
      }
    }
    else if (strcmp(command, "ch") == 0) {
      if (pool) {
        pool->clear_history();
          std::cout << "The mutation history has been cleared." << std::endl;
      }
      else {
        std::cout << "No active session." << std::endl;
      }
    }
    else if (strcmp(command, "?") == 0) {
      show_commands();
    }
    else {
      std::cout << '`' << command << "` is unknown." << std::endl;
      show_commands();
    }

    return quit_if_nonzero;
  }

  void mainloop() {
    for (int quit_if_nonzero = 0; !quit_if_nonzero;) {
      char *input = readline("loop> ");
      if (!input) {
        puts("quit\n");
        break;
      }
      add_history(input);
      quit_if_nonzero = dispatch_command(input);
      free(input);
    }
  }

public:
  interactive_session()
    : pool(nullptr),
      bp(),
      active_level(LOG_NONE),
      new_level(LOG_NONE),
      processed_generation(0) {}
  ~interactive_session() {
    if (pool) delete pool;
  }

  void start() {
    mainloop();
  }
};

int main(int argc, char *argv[]) {
  interactive_session session;
  session.start();
  return 0;
}
