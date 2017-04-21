#include <cstdlib>
#include <fstream>
#include <map>

#include <ifaddrs.h>
#include <sys/types.h>
#include <arpa/inet.h>

#include <curlpp/cURLpp.hpp>
#include <curlpp/Easy.hpp>
#include <curlpp/Options.hpp>
#include <curlpp/Exception.hpp>

#include "comm.hpp"

std::map<std::string, std::string> get_local_addrs() {
  std::map<std::string, std::string> interfaces;
  struct ifaddrs *addrs = nullptr;
  if (getifaddrs(&addrs) == 0) {
    for (auto it = addrs; it; it = it->ifa_next) {
        if (it->ifa_addr && it->ifa_addr->sa_family == AF_INET) {
          auto inet_addr = reinterpret_cast<struct sockaddr_in*>(it->ifa_addr);
          interfaces[it->ifa_name] = inet_ntoa(inet_addr->sin_addr);
        }
    }
    freeifaddrs(addrs);
  }
  return interfaces;
}

void advertise_myself(const char *source_interface,
                      const char *destination_url) {
  std::string interface = get_local_addrs()[source_interface];
  if (interface.size() > 0) {
    try {
      curlpp::Cleanup cleaner;

      curlpp::Easy request;
      request.setOpt(new curlpp::options::Url(destination_url));

      std::list<std::string> header;
      header.push_back("Content-Type: text/plain");
      request.setOpt(new curlpp::options::HttpHeader(header));

      request.setOpt(new curlpp::options::PostFields(interface));
      request.setOpt(new curlpp::options::PostFieldSize(interface.size()));

      std::ofstream devnull("/dev/null");
      devnull << request << std::endl << request << std::endl;
    }
    catch (curlpp::LogicError &e) {
      std::cout << e.what() << std::endl;
    }
    catch (curlpp::RuntimeError &e) {
      std::cout << e.what() << std::endl;
    }
  }
}
