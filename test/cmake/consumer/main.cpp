#include <json/json.h>

#include <iostream>

int main() {
  Json::Value root;
  root["answer"] = 42;
  std::cout << root.toStyledString();
  return root["answer"].asInt() == 42 ? 0 : 1;
}
