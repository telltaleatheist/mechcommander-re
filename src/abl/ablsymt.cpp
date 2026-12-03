// abl\Ablsymt: the symbol tables, binary trees of names in the scopes' display, and the types (the original's
// L:\mcx\abl\Ablsymt.cpp). MC1-49. docs/abl.md, "Symbol tables".
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "abl/ablgen.h"

AblAddr SymTableDisplay[3] = {};  // 0x007d6aa4
int32_t level = 0;                // 0x007d6a64
AblAddr IntegerTypePtr = 0;       // 0x007d6ab0
AblAddr CharTypePtr = 0;          // 0x007d6aa0
AblAddr RealTypePtr = 0;          // 0x007d6b1c
AblAddr BooleanTypePtr = 0;       // 0x007d6b18
Type DummyType = {};              // 0x007d6b28 (kDummyType)
// The original's holds 25 (to 0x007d6b17); a 26th library's goes on BooleanTypePtr. FIX (A): a slot of its own.
AblAddr LibrariesUsed[26] = {};   // 0x007d6ab4
int32_t NumLibrariesUsed = 0;     // 0x007d6b20

// MCX.EXE 2.99.7.2601 @ 0x0062ce70 ?searchLocalSymTable@@YAXAAPAU_SymTableNode@@@Z (searchLocalSymTable)
void searchLocalSymTable(AblAddr& idPtr) { idPtr = searchSymTable(wordString, SymTableDisplay[level]); }

// MCX.EXE 2.99.7.2601 @ 0x0062cea0 ?searchAllSymTables@@YAXAAPAU_SymTableNode@@@Z (searchAllSymTables)
void searchAllSymTables(AblAddr& idPtr) { idPtr = searchSymTableDisplay(wordString); }

// MCX.EXE 2.99.7.2601 @ 0x0062cec0 ?enterLocalSymTable@@YAXAAPAU_SymTableNode@@@Z (enterLocalSymTable)
void enterLocalSymTable(AblAddr& idPtr) { idPtr = enterSymTable(wordString, &SymTableDisplay[level]); }

// MCX.EXE 2.99.7.2601 @ 0x0062cef0 ?searchAndFindAllSymTables@@YAXAAPAU_SymTableNode@@@Z (searchAndFindAllSymTables)
// Not found: error 13, and the name entered here, undefined, of DummyType.
void searchAndFindAllSymTables(AblAddr& idPtr) {
  idPtr = searchSymTableDisplay(wordString);
  if (idPtr == 0) {
    syntaxError(ABL_ERR_SYNTAX_UNDEFINED_IDENTIFIER);
    AblAddr node = enterSymTable(wordString, &SymTableDisplay[level]);
    sym(node)->defnKey = DFN_UNDEFINED;
    idPtr = node;
    sym(node)->typePtr = kDummyType;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0062cf40 ?searchAndEnterLocalSymTable@@YAXAAPAU_SymTableNode@@@Z (searchAndEnterLocalSymTable)
// (searchAndEnterLocalSymTable)
void searchAndEnterLocalSymTable(AblAddr& idPtr) {
  idPtr = searchSymTable(wordString, SymTableDisplay[level]);
  if (idPtr == 0) {
    idPtr = enterSymTable(wordString, &SymTableDisplay[level]);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_REDEFINED_IDENTIFIER);
}

// MCX.EXE 2.99.7.2601 @ 0x0062cfa0 ?searchAndEnterThisTable@@YAXAAPAU_SymTableNode@@PAU1@@Z (searchAndEnterThisTable)
// The new node goes into the local copy of the root: entered into an empty table it is lost to the caller's root.
void searchAndEnterThisTable(AblAddr& idPtr, AblAddr root) {
  idPtr = searchSymTable(wordString, root);
  if (idPtr == 0) {
    idPtr = enterSymTable(wordString, &root);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_REDEFINED_IDENTIFIER);
}

// MCX.EXE 2.99.7.2601 @ 0x0062cff0 ?createType@@YAPAU_Type@@XZ (createType)
AblAddr createType() {
  AblAddr type = ablMalloc(AblSymTableHeap, sizeof(Type));
  if (type == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc newType ");
  Type* t = typ(type);
  t->numInstances = 1;
  t->form = FRM_NONE;
  t->size = 0;
  t->typeIdPtr = 0;
  return type;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d040 ?setType@@YAPAU_Type@@PAU1@@Z (setType)
AblAddr setType(AblAddr type) {
  if (type) typ(type)->numInstances++;
  return type;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d050 ?clearType@@YAXAAPAU_Type@@@Z (clearType)
void clearType(AblAddr& type) {
  if (type && --typ(type)->numInstances == 0) {
    ablFree(AblSymTableHeap, type);
    type = 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0062d080 ?recordLibraryUsed@@YAXPAU_SymTableNode@@@Z (recordLibraryUsed)
void recordLibraryUsed(AblAddr memberNodePtr) {
  AblAddr library = sym(memberNodePtr)->library;
  for (int32_t i = 0; i < NumLibrariesUsed; i++)
    if (LibrariesUsed[i] == library) return;
  if (NumLibrariesUsed > 0x19) Fatal(0, " ABL: Too many libraries referenced from module ");
  // FIX (A): past 25 (only with Fatal ignored) the original writes over BooleanTypePtr and then on past it.
  if (NumLibrariesUsed < 26) LibrariesUsed[NumLibrariesUsed] = library;
  NumLibrariesUsed++;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d0e0 ?searchSymTable@@YAPAU_SymTableNode@@PADPAU1@@Z (searchSymTable)
AblAddr searchSymTable(const char* name, AblAddr nodePtr) {
  while (nodePtr) {
    int cmp = strcmp(name, str(sym(nodePtr)->name));
    if (cmp == 0) return nodePtr;
    nodePtr = cmp < 0 ? sym(nodePtr)->left : sym(nodePtr)->right;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d140 ?searchLibrarySymTable@@YAPAU_SymTableNode@@PADPAU1@@Z (searchLibrarySymTable)
// The whole tree, and inside each library module's own table.
AblAddr searchLibrarySymTable(const char* name, AblAddr nodePtr) {
  if (nodePtr) {
    SymTableNode* node = sym(nodePtr);
    if (strcmp(name, str(node->name)) == 0) return nodePtr;
    if (node->library != 0 && node->defnKey == DFN_MODULE) {
      AblAddr found = searchSymTable(name, node->defn.routine.localSymTable);
      if (found) return found;
    }
    AblAddr found = searchLibrarySymTable(name, node->left);
    if (found) return found;
    found = searchLibrarySymTable(name, node->right);
    if (found) return found;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d1d0 ?searchLibrarySymTableDisplay@@YAPAU_SymTableNode@@PAD@Z (searchLibrarySymTableDisplay)
// (searchLibrarySymTableDisplay)
AblAddr searchLibrarySymTableDisplay(const char* name) { return searchLibrarySymTable(name, SymTableDisplay[0]); }

// MCX.EXE 2.99.7.2601 @ 0x0062d1f0 ?searchSymTableDisplay@@YAPAU_SymTableNode@@PAD@Z (searchSymTableDisplay)
// "library.name": the name in that library module's table. A '.' in the name is cut there for good (the caller's
// wordString keeps only the library's name).
AblAddr searchSymTableDisplay(char* name) {
  char* dot = strchr(name, '.');
  if (!dot) {
    for (int32_t i = level; i >= 0; i--) {
      AblAddr found = searchSymTable(name, SymTableDisplay[i]);
      if (found) return found;
    }
    AblAddr found = searchLibrarySymTableDisplay(name);
    if (found) recordLibraryUsed(found);
    return found;
  }
  *dot = 0;
  AblAddr library = searchSymTable(name, SymTableDisplay[0]);
  if (!library) return 0;
  AblAddr found = searchSymTable(dot + 1, sym(library)->defn.routine.localSymTable);
  if (!found) return 0;
  recordLibraryUsed(found);
  return found;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d2a0 ?enterSymTable@@YAPAU_SymTableNode@@PADPAPAU1@@Z (enterSymTable)
// A new node of the name at the current level; +0x24..+0x38 and +0x40 are left as the heap had them.
AblAddr enterSymTable(const char* name, AblAddr* ptrToNodePtr) {
  AblAddr newNode = ablMalloc(AblSymTableHeap, sizeof(SymTableNode));
  if (newNode == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc symbol ");
  size_t length = strlen(name) + 1;
  AblAddr nameCopy = ablMalloc(AblSymTableHeap, static_cast<uint32_t>(length));
  SymTableNode* node = sym(newNode);
  node->name = nameCopy;
  if (nameCopy == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc symbol name ");
  memcpy(str(nameCopy), name, length);
  node->left = 0;
  node->level = level;
  node->parent = 0;
  node->right = 0;
  node->next = 0;
  node->info = 0;
  node->defnKey = DFN_UNDEFINED;
  node->defn.raw[0] = 0;
  node->defn.raw[1] = 0;
  node->typePtr = 0;
  node->labelIndex = 0;
  AblAddr parent = 0;
  AblAddr* link = ptrToNodePtr;
  AblAddr at = *link;
  while (at) {
    int cmp = strcmp(name, str(sym(at)->name));
    link = cmp < 0 ? &sym(at)->left : &sym(at)->right;
    parent = at;
    at = *link;
  }
  *link = newNode;
  node->parent = parent;
  return newNode;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d3a0 ?insertSymTable@@YAPAU_SymTableNode@@PAPAU1@PAU1@@Z (insertSymTable)
// Never called; preserved.
AblAddr insertSymTable(AblAddr* tableRoot, AblAddr newNode) {
  SymTableNode* node = sym(newNode);
  node->left = 0;
  node->parent = 0;
  node->right = 0;
  AblAddr parent = 0;
  AblAddr* link = tableRoot;
  AblAddr at = *link;
  while (at) {
    int cmp = strcmp(str(node->name), str(sym(at)->name));
    link = cmp < 0 ? &sym(at)->left : &sym(at)->right;
    parent = at;
    at = *link;
  }
  node->parent = parent;
  *link = newNode;
  return newNode;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d410 ?extractSymTable@@YAPAU_SymTableNode@@PAPAU1@PAU1@@Z (extractSymTable)
// Never called; preserved. A node with two children takes the place of the left subtree's leftmost node (its test
// for "no right child" sits inside the test for "both children", so the successor branch is dead).
AblAddr extractSymTable(AblAddr* tableRoot, AblAddr nodeKill) {
  AblAddr spliced = nodeKill;
  SymTableNode* kill = sym(nodeKill);
  if (kill->left != 0 && kill->right != 0) {
    // (the original's "right == 0" branch, never taken: up the parents while coming from the right)
    for (AblAddr at = kill->left; at; at = sym(at)->left) spliced = at;
  }
  SymTableNode* s = sym(spliced);
  AblAddr child = s->left;
  if (child != 0 || (child = s->right) != 0) sym(child)->parent = s->parent;
  if (s->parent == 0) {
    *tableRoot = child;
  } else if (spliced == sym(s->parent)->left) {
    sym(s->parent)->left = child;
  } else {
    sym(s->parent)->right = child;
  }
  if (spliced != nodeKill) {
    kill->next = s->next;
    kill->name = s->name;
    kill->info = s->info;
    kill->defnKey = s->defnKey;
    for (int i = 0; i < 8; i++) kill->defn.raw[i] = s->defn.raw[i];
    kill->typePtr = s->typePtr;
    kill->level = s->level;
    kill->labelIndex = s->labelIndex;
  }
  return spliced;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d4c0 ?enterStandardRoutine@@YAXPADW4RoutineKey@@W4DefinitionType@@H@Z (enterStandardRoutine)
// (enterStandardRoutine)
// The last argument (1 for the orders) is not kept.
void enterStandardRoutine(const char* name, int32_t routineKey, int32_t defnKey, int32_t /*paramCount*/) {
  AblAddr node = enterSymTable(name, &SymTableDisplay[level]);
  SymTableNode* n = sym(node);
  n->defnKey = defnKey;
  n->defn.routine.key = routineKey;
  n->defn.routine.params = 0;
  n->defn.routine.localSymTable = 0;
  n->library = 0;
  n->typePtr = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d500 ?enterScope@@YAXPAU_SymTableNode@@@Z (enterScope)
void enterScope(AblAddr symTableRoot) {
  if (++level > 2) {
    syntaxError(ABL_ERR_SYNTAX_NESTING_TOO_DEEP);
    ablExit(-0x11);
  }
  SymTableDisplay[level] = symTableRoot;
}

// MCX.EXE 2.99.7.2601 @ 0x0062d530 ?exitScope@@YAPAU_SymTableNode@@XZ (exitScope)
AblAddr exitScope() { return SymTableDisplay[level--]; }

namespace {
struct StandardRoutine {
  const char* name;
  int32_t key;
  int32_t orders;
};
// initSymTable's built-ins, in its order (the order they enter the tree). Two names share a key: getpilotwounds
// and setpilotwounds are both 0x94. docs/abl.md, "Built-in functions".
const StandardRoutine standardRoutines[] = {
  {"return", 2, 0},
  {"print", 3, 0},
  {"concat", 4, 0},
  {"abs", 5, 0},
  {"random", 9, 0},
  {"round", 6, 0},
  {"sqrt", 7, 0},
  {"trunc", 8, 0},
  {"getmodulehandle", 0xd, 0},
  {"getmodulename", 0xe, 0},
  {"setmodulename", 0xf, 0},
  {"setmaxloops", 10, 0},
  {"fatal", 0xb, 0},
  {"assert", 0xc, 0},
  {"getmode", 0x10, 0},
  {"getaction", 0x11, 0},
  {"getphase", 0x12, 0},
  {"getid", 0x13, 0},
  {"gettime", 0x14, 0},
  {"gettimeleft", 0x15, 0},
  {"selectobject", 0x19, 0},
  {"selectunit", 0x17, 0},
  {"selectwarrior", 0x18, 0},
  {"getwarriorstatus", 0x16, 0},
  {"getcontacts", 0x1a, 0},
  {"getenemycount", 0x1b, 0},
  {"selectcontact", 0x1c, 0},
  {"getcontactid", 0x1d, 0},
  {"iscontact", 0x1e, 0},
  {"getcontactstatus", 0x1f, 0},
  {"getcontactrelativeposition", 0x20, 0},
  {"setguardobjective", 0x21, 0},
  {"setguardpoint", 0x22, 0},
  {"setguardradii", 0x23, 0},
  {"getguardobjective", 0x24, 0},
  {"getguardpoint", 0x25, 0},
  {"getguardradii", 0x26, 0},
  {"getguarddistanceto", 0x27, 0},
  {"gettarget", 0x28, 0},
  {"settarget", 0x29, 0},
  {"getweaponsready", 0x2a, 0},
  {"getweaponslocked", 0x2b, 0},
  {"getweaponsinrange", 0x2c, 0},
  {"getweaponshots", 0x2d, 0},
  {"getweaponranges", 0x2e, 0},
  {"getobjectposition", 0x2f, 0},
  {"getintegermemory", 0x30, 0},
  {"getrealmemory", 0x31, 0},
  {"getalarmtriggers", 0x32, 0},
  {"getchallenger", 0x33, 0},
  {"gettimewithoutorders", 0x38, 0},
  {"getfireranges", 0x34, 0},
  {"getattackers", 0x35, 0},
  {"getattackerinfo", 0x36, 0},
  {"setchallenger", 0x37, 0},
  {"setmode", 0x3a, 0},
  {"setaction", 0x3b, 0},
  {"setphase", 0x3c, 0},
  {"setmovegoal", 0x3e, 0},
  {"setupdatetime", 0x3d, 0},
  {"setintegermemory", 0x3f, 0},
  {"setrealmemory", 0x40, 0},
  {"startfieldscan", 0x43, 0},
  {"startvehiclescan", 0x47, 0},
  {"startenemyscan", 0x44, 0},
  {"startfriendlyscan", 0x45, 0},
  {"startmovepath", 0x46, 0},
  {"hasmovegoal", 0x48, 0},
  {"hasmovepath", 0x49, 0},
  {"sortweapons", 0x4a, 0},
  {"timetoimpact", 0x4b, 0},
  {"fireweapon", 0x4c, 0},
  {"getvisualrange", 0x4d, 0},
  {"getunitmates", 0x4e, 0},
  {"gettacorder", 0x4f, 0},
  {"getlasttacorder", 0x50, 0},
  {"setordermode", 0x51, 1},
  {"orderwait", 0x53, 1},
  {"ordermoveto", 0x54, 1},
  {"ordermovetoobject", 0x55, 1},
  {"ordermovetocontact", 0x56, 1},
  {"ordertraversepath", 0x57, 1},
  {"orderpatrolpath", 0x58, 1},
  {"orderpowerdown", 0x5a, 1},
  {"orderpowerup", 0x59, 1},
  {"orderattackobject", 0x5b, 1},
  {"orderattackcontact", 0x5c, 1},
  {"attackthreat", 0x5d, 1},
  {"attackclosesttarget", 0x5e, 1},
  {"attackperorders", 0x5f, 1},
  {"orderwithdraw", 0x61, 1},
  {"retreat", 0x62, 1},
  {"openfire", 99, 1},
  {"fireuponenemyfireonly", 100, 1},
  {"damageobject", 0x65, 1},
  {"setattackradius", 0x66, 1},
  {"ordertest", 0x67, 1},
  {"playsmacker", 0x68, 0},
  {"fileexists", 0x69, 0},
  {"objectchangesides", 0x6a, 0},
  {"distancetoobject", 0x6b, 0},
  {"distancetoposition", 0x6c, 0},
  {"objectsuicide", 0x6d, 0},
  {"objectcreate", 0x6e, 0},
  {"objectexists", 0x6f, 0},
  {"objectstatus", 0x70, 0},
  {"objectstatuscount", 0x8a, 0},
  {"objectvisible", 0x71, 0},
  {"objectside", 0x73, 0},
  {"objectcommander", 0x74, 0},
  {"objectclass", 0x72, 0},
  {"settimer", 0x75, 0},
  {"checktimer", 0x76, 0},
  {"endtimer", 0x77, 0},
  {"setobjectivetimer", 0x78, 0},
  {"checkobjectivetimer", 0x79, 0},
  {"setobjectivestatus", 0x7a, 0},
  {"checkobjectivestatus", 0x7b, 0},
  {"setobjectivetype", 0x7c, 0},
  {"checkobjectivetype", 0x7d, 0},
  {"playdigitalmusic", 0x7e, 0},
  {"stopmusic", 0x7f, 0},
  {"playsoundeffect", 0x80, 0},
  {"playvideo", 0x81, 0},
  {"setradio", 0x39, 0},
  {"playspeech", 0x82, 0},
  {"playbetty", 0x83, 0},
  {"setobjectactive", 0x84, 0},
  {"objectinwithdrawal", 0x85, 0},
  {"objecttypeid", 0x86, 0},
  {"getterrainobjectpartid", 0x87, 0},
  {"getvehiclepartid", 0x88, 0},
  {"getweaponammo", 0x89, 0},
  {"inarea", 0x8b, 0},
  {"getsensorsworking", 0x8e, 0},
  {"getcurrentbrvalue", 0x8f, 0},
  {"setcurrentbrvalue", 0x90, 0},
  {"getarmorpts", 0x91, 0},
  {"getmaxarmor", 0x92, 0},
  {"getpilotid", 0x93, 0},
  {"getpilotwounds", 0x94, 0},
  {"setpilotwounds", 0x94, 0},
  {"getobjectactive", 0x96, 0},
  {"getobjectdamage", 0x99, 0},
  {"setobjectdamage", 0x9a, 0},
  {"getobjectdmgpts", 0x97, 0},
  {"getobjectmaxdmg", 0x98, 0},
  {"getglobalvalue", 0x9b, 0},
  {"setglobalvalue", 0x9c, 0},
  {"setobjectivepos", 0x9d, 0},
  {"setmoverbehavior", 0x9e, 0},
  {"setmoveroverlayweight", 0x9f, 0},
  {"setpotentialcontact", 0xa0, 0},
  {"setsensorrange", 0xa1, 0},
  {"settonnage", 0xa2, 0},
  {"playwavefile", 0xa3, 0},
  {"setexplosiondamage", 0xa4, 0},
  {"setexplosionradius", 0xa5, 0},
  {"setsalvage", 0xa7, 0},
  {"setsalvagestatus", 0xa8, 0},
  {"setanimation", 0xa9, 0},
  {"setrevealed", 0xaa, 0},
  {"getsalvage", 0xa6, 0},
  {"orderrefit", 0xab, 0},
  {"setcaptured", 0xad, 0},
  {"setcaptureable", 0xae, 0},
  {"ordercapture", 0xac, 0},
  {"iscaptured", 0xaf, 0},
  {"iscapturable", 0xb0, 0},
  {"wasevercapturable", 0xb1, 0},
  {"setbuildingname", 0xb2, 0},
  {"callstrike", 0xb3, 0},
  {"orderloadelementals", 0xb4, 0},
  {"orderdeployelementals", 0xb5, 0},
  {"addprisoner", 0xb6, 0},
  {"settrainspeed", 0xb7, 0},
  {"lockgateopen", 0xb8, 0},
  {"lockgateclosed", 0xb9, 0},
  {"releasegatelock", 0xba, 0},
  {"isgateopen", 0xbb, 0},
  {"callstrikeex", 0xbc, 0},
  {"getrelativepositiontopoint", 0x8c, 0},
  {"getrelativepositiontoobject", 0x8d, 0},
  {"getunitstatus", 0xbd, 0},
  {"repair", 0xbe, 0},
  {"getfixed", 0xbf, 0},
  {"getrepairstate", 0xc0, 0},
  {"isteamtargeting", 0xc1, 0},
  {"sendmessage", 0xc2, 0},
  {"getmessage", 0xc3, 0},
  {"gethometeam", 0xc4, 0},
  {"getstrikes", 0xc6, 0},
  {"setstrikes", 0xc5, 0},
  {"addstrikes", 200, 0},
  {"isserver", 199, 0},
};
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0062d550 ?initSymTable@@YAXXZ (initSymTable)
// The module level's table (display 0): the types integer, char, real and boolean, the constants false and true,
// and the built-in functions.
void initSymTable() {
  SymTableDisplay[0] = 0;
  AblAddr integerIdPtr = enterSymTable("integer", &SymTableDisplay[level]);
  AblAddr charIdPtr = enterSymTable("char", &SymTableDisplay[level]);
  AblAddr realIdPtr = enterSymTable("real", &SymTableDisplay[level]);
  AblAddr booleanIdPtr = enterSymTable("boolean", &SymTableDisplay[level]);
  AblAddr falseIdPtr = enterSymTable("false", &SymTableDisplay[level]);
  AblAddr trueIdPtr = enterSymTable("true", &SymTableDisplay[level]);
  if ((IntegerTypePtr = createType()) == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc Integer Type ");
  if ((CharTypePtr = createType()) == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc Char Type ");
  if ((RealTypePtr = createType()) == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc Real Type ");
  if ((BooleanTypePtr = createType()) == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc Boolean Type ");
  sym(integerIdPtr)->defnKey = DFN_TYPE;
  sym(integerIdPtr)->typePtr = IntegerTypePtr;
  typ(IntegerTypePtr)->form = FRM_SCALAR;
  typ(IntegerTypePtr)->size = 4;
  typ(IntegerTypePtr)->typeIdPtr = integerIdPtr;
  sym(charIdPtr)->defnKey = DFN_TYPE;
  sym(charIdPtr)->typePtr = CharTypePtr;
  typ(CharTypePtr)->form = FRM_SCALAR;
  typ(CharTypePtr)->size = 1;
  typ(CharTypePtr)->typeIdPtr = charIdPtr;
  sym(realIdPtr)->defnKey = DFN_TYPE;
  sym(realIdPtr)->typePtr = RealTypePtr;
  typ(RealTypePtr)->form = FRM_SCALAR;
  typ(RealTypePtr)->size = 4;
  typ(RealTypePtr)->typeIdPtr = realIdPtr;
  sym(booleanIdPtr)->defnKey = DFN_TYPE;
  sym(booleanIdPtr)->typePtr = BooleanTypePtr;
  Type* boolean = typ(BooleanTypePtr);
  boolean->form = FRM_ENUM;
  boolean->size = 4;
  boolean->typeIdPtr = booleanIdPtr;
  boolean->info.enumeration.max = 1;
  boolean->info.enumeration.constIdPtr = falseIdPtr;
  sym(falseIdPtr)->defnKey = DFN_CONST;
  sym(falseIdPtr)->defn.constant.integer = 0;
  sym(falseIdPtr)->typePtr = BooleanTypePtr;
  sym(falseIdPtr)->next = trueIdPtr;
  sym(trueIdPtr)->defnKey = DFN_CONST;
  sym(trueIdPtr)->defn.constant.integer = 1;
  sym(trueIdPtr)->typePtr = BooleanTypePtr;
  for (const StandardRoutine& r : standardRoutines) enterStandardRoutine(r.name, r.key, DFN_FUNCTION, r.orders);
}

// MCX.EXE 2.99.7.2601 @ 0x0062e4d0 ?freeSymTable@@YAXPAU_SymTableNode@@@Z (freeSymTable)
// Empty in the original.
void freeSymTable(AblAddr) {}
