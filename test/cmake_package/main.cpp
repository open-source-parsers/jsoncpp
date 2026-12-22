#include <json/json.h>

int main() {
  Json::Value value("package consumer");
  return value.asString() == "package consumer" ? 0 : 1;
}
