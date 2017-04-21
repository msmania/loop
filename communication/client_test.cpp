#include <map>
#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "comm.hpp"

TEST(comm, get_local_addrs) {
  auto interfaces = get_local_addrs();
  /*for (auto it : interfaces) {
    std::cout << it.first << ": " << it.second << std::endl;
  }*/
  EXPECT_STREQ(interfaces["lo"].c_str(), "127.0.0.1");
}

TEST(comm, advertise) {
  advertise_myself("lo", "http://localhost:8000/pools");
}
