#pragma once
// UPGRADE (mouse wheel): docs/mouse-wheel.md
#include <cstdint>
#include <string>

class aObject;

namespace upgrades::wheel {

constexpr bool kDefaultOn = true;

bool& enabled();
bool readLine(const std::string& name, const std::string& value);
bool save(const std::string& path, bool value);

void add(float y);
int32_t take();
void reset();

bool scroll(aObject* at, int32_t notches);
void deliver();

}  // namespace upgrades::wheel
