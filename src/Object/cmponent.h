#pragma once
// object\cmponent: the master component table, every part a mech or vehicle can carry (the original's
// L:\mcx\Object\Cmponent.cpp). docs/objects.md, "The parts table".
#include <cstddef>
#include <cstdint>

// The kinds of part (MasterComponent::form), by their names in the table (ComponentFormString).
enum ComponentForm : int32_t {
  COMPONENT_FORM_SIMPLE = 0,
  COMPONENT_FORM_COCKPIT = 1,
  COMPONENT_FORM_SENSOR = 2,
  COMPONENT_FORM_ACTUATOR = 3,
  COMPONENT_FORM_ENGINE = 4,
  COMPONENT_FORM_HEATSINK = 5,
  COMPONENT_FORM_WEAPON = 6,
  COMPONENT_FORM_WEAPON_ENERGY = 7,
  COMPONENT_FORM_WEAPON_BALLISTIC = 8,
  COMPONENT_FORM_WEAPON_MISSILE = 9,
  COMPONENT_FORM_AMMO = 10,
  COMPONENT_FORM_JUMPJET = 11,
  COMPONENT_FORM_CASE = 12,
  COMPONENT_FORM_LIFESUPPORT = 13,
  COMPONENT_FORM_GYROSCOPE = 14,
  COMPONENT_FORM_POWER_AMPLIFIER = 15,
  COMPONENT_FORM_ECM = 16,
  COMPONENT_FORM_PROBE = 17,
  COMPONENT_FORM_JAMMER = 18,
  COMPONENT_FORM_BULK = 19,
};

// A weapon's figures (MasterComponent +0x54 on).
struct MasterWeaponStats {
  float heat;                          // +0x54 the table's heat, rounded toward 0
  float damage;                        // +0x58
  float recycleTime;                   // +0x5c
  int32_t numMissiles;                 // +0x60
  uint8_t missileType;                 // +0x64 1 SRM, 2 LRM, 3 ST, 4 a ballistic "1"; 0 anything else
  uint8_t ammoMasterId;                // +0x65 "Master ID"
  uint8_t pad66[2];                    // +0x66
  float range[4];                      // +0x68 min, short, medium, long: the table's times the range factor
  uint8_t flags;                       // +0x78 1 streak, 2 inferno, 4 LBX, 8 artillery
  uint8_t pad79;                       // +0x79
  int16_t type;                        // +0x7a
  uint8_t field;                       // +0x7c
  uint8_t pad7d[3];                    // +0x7d
};
// A sensor's, probe's, jammer's or ECM's (+0x54 on).
struct MasterSensorStats {
  float range;                         // +0x54 (a sensor's times the sensor factor)
  float effect;                        // +0x58 an ECM's
};
// Ammo's and a jump jet's (+0x54 on).
struct MasterCountStats {
  int32_t amount;                      // +0x54
  float value;                         // +0x58 ammo's
};

// One part, 0x84 bytes, as the original lays it out: the table is an array of them in systemHeap, read by index.
// The names follow the table's columns (and MC2's, where they match).
class MasterComponent {
 public:
  int32_t masterID;                    // +0x00 -1: none ("undefined" in the table)
  int32_t resourcePoints;              // +0x04 "RP"
  int32_t form;                        // +0x08 ComponentForm
  char name[30];                       // +0x0c no room for its end: a 30-letter name runs on into abbreviation
  char abbreviation[15];               // +0x2a
  char abbreviationEnd;                // +0x39 always 0
  uint8_t pad3a[2];                    // +0x3a
  float tonnage;                       // +0x3c
  int8_t size;                         // +0x40 "crits"
  int8_t health;                       // +0x41
  int8_t criticalSpacesReq[8];         // +0x42 head, CT, LT, RT, LA, RA, LL, RL: -1 "No", 0 "Yes", else the number
  int8_t disableLevel;                 // +0x4a
  uint8_t uses;                        // +0x4b 2 vehicles, 1 fits both, 0x10 Clan, 0x20 Inner Sphere (0x30 both)
  uint8_t techBase;                    // +0x4c 1 Clan, 2 Inner Sphere, 3 both; left as it was for anything else
  uint8_t pad4d[3];                    // +0x4d
  float CV;                            // +0x50 "BR"
  // +0x54 the form's own figures (below).
  union {
    MasterWeaponStats weapon;
    MasterSensorStats sensor;
    int16_t shortValue;                // an engine's or heat sink's
    MasterCountStats count;
    uint8_t stats[0x2c];
  };
  uint32_t art;                        // +0x80

  static void* operator new(size_t size);
  static void operator delete(void* p);

  void destroy();
  int32_t initEXCEL(char* line, uint8_t masterId, float rangeFactor, float sensorFactor);
  int32_t isOffensiveWeapon();
  int32_t isDefensiveWeapon();
  void multiplyWeaponRanges(float factor);
};
static_assert(sizeof(MasterComponent) == 0x84, "MasterComponent is the original's 0x84 bytes");
static_assert(offsetof(MasterComponent, weapon.range) == 0x68, "the ranges at +0x68");
static_assert(offsetof(MasterComponent, weapon.type) == 0x7a, "the weapon type at +0x7a");
static_assert(offsetof(MasterComponent, art) == 0x80, "art at +0x80");

extern MasterComponent* MasterComponentList;        // 0x007dd054
extern int32_t NumMasterComponents;                 // 0x007dd050
extern int32_t MasterArmActuatorID;                 // 0x0078ebb8
extern int32_t MasterLegActuatorID;                 // 0x0078ebbc
extern int32_t MasterClanAntiMissileSystemID;       // 0x0078ebc0
extern int32_t MasterInnerSphereAntiMissileSystemID;  // 0x0078ebc4
extern const char* ComponentFormString[21];         // 0x0078eb64 the form names, then none

int32_t initMasterComponentListEXCEL(const char* fileName, int32_t count, float rangeFactor, float sensorFactor);
void multiplyMasterWeaponRanges(float factor);
