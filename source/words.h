// Names: of categories, people, weapons, moves, pictures, the opening film's models. Ours or the historical ones; no data of the game.
// kObjectNames, kUnits and kDiscFiles come from object_names.txt, units.csv and disc_files.txt (CMakeLists.txt).
#pragma once
#include "lists.h"

struct CategoryName { const char *key, *name, *cover; };
struct MoveName { int group; const char *name, *numbers; };
struct Soldier { int body; const char* name; int banks[5]; };
struct Drawing { const char *category, *file, *name; };

constexpr CategoryName kCategories[] = {
    {"officers", "Officers", ""}, {"generals", "Generals", ""}, {"soldiers", "Soldiers", ""}, {"horses", "Horses", "Horse with armour"},
    {"weapons", "Weapons", "Lu Bu's halberd"}, {"nature", "Trees and nature", "Green tree"}, {"buildings", "Buildings and tents", "Pagoda"},
    {"walls", "Walls and gates", "Fortress gate"}, {"bridges", "Bridges and platforms", "Red bridge"}, {"ships", "Ships and siege engines", "War junk 1"},
    {"things", "Things", "Brazier 1"}, {"items", "Items and extras", "Memory card icon: Shu"}, {"opening", "The opening film", "The blue general"},
    {"pictures", "Pictures", ""}, {"effects", "Effects and lettering", "Star"},
};
constexpr const char* kOfficers[] = {
    "Zhao Yun", "Guan Yu", "Zhang Fei", "Xiahou Dun", "Dian Wei", "Xu Zhu", "Zhou Yu", "Lu Xun", "Taishi Ci", "Diao Chan", "Zhuge Liang", "Cao Cao", "Lu Bu",
    "Sun Shang Xiang", "Liu Bei", "Sun Jian", "Sun Quan", "Dong Zhuo", "Yuan Shao", "Ma Chao", "Huang Zhong", "Xiahou Yuan", "Zhang Liao", "Sima Yi", "Lu Meng", "Gan Ning",
    "Jiang Wei", "Zhang Jiao",
};
// Our labels of the body and move files (disc_files.txt), in the order of the game's own numbers.
constexpr const char* kBodies[] = {
    "zhao-yun", "guan-yu", "zhang-fei", "xiahou-dun", "dian-wei", "xu-zhu", "zhou-yu", "lu-xun", "taishi-ci", "diao-chan", "zhuge-liang", "cao-cao", "lu-bu",
    "sun-shang-xiang", "liu-bei", "sun-jian", "sun-quan", "dong-zhuo", "yuan-shao", "ma-chao", "huang-zhong", "xiahou-yuan", "zhang-liao", "sima-yi", "lu-meng",
    "gan-ning", "jiang-wei", "zhang-jiao", "private", "major", "lady-guard", "corporal", "bowman", "first-bow", "turban-trooper", "turban-captain", "gate-captain-1",
    "gate-captain-2", "gate-captain-3",
};
constexpr const char* kBanks[] = {
    "zhao-yun", "guan-yu", "zhang-fei", "xiahou-dun", "dian-wei", "xu-zhu", "zhou-yu", "lu-xun", "taishi-ci", "diao-chan", "zhuge-liang", "cao-cao", "lu-bu",
    "sun-shang-xiang", "with-bow", "with-crossbow", "with-sword-1", "with-sword-2", "with-sword-3", "with-sword-4", "with-spear-1", "with-spear-2", "with-halberd-1",
    "with-halberd-2", "horse",
};
constexpr const char* kWeapons[] = {
    "weapon-of-zhao-yun", "weapon-of-guan-yu", "weapon-of-zhang-fei", "weapon-of-xiahou-dun", "weapon-of-dian-wei", "weapon-of-xu-zhu", "weapon-of-zhou-yu",
    "weapon-of-lu-xun", "weapon-of-taishi-ci", "weapon-of-diao-chan", "weapon-of-zhuge-liang", "weapon-of-cao-cao", "weapon-of-lu-bu", "weapon-of-sun-shang-xiang",
    "bow", "crossbow", "sword-1", "sword-2", "sword-3", "sword-4", "spear-1", "spear-2", "halberd-1", "halberd-2", "arrow",
};
constexpr const char* kOwn[] = {
    "spear", "glaive", "spear", "sword", "axe", "club", "sword", "twin swords", "twin rods", "twin maces", "fan", "sword", "halberd", "rings",
};
constexpr const char* kKinds[] = {
    "Bow", "Crossbow", "Sword 1", "Sword 2", "Sword 3", "Sword 4", "Spear 1", "Spear 2", "Halberd 1", "Halberd 2",
};
constexpr Soldier kSoldiers[] = {
    {28, "Private", {16, 20, 22}}, {31, "Corporal, Sergeant", {16, 20, 22}}, {29, "Major, Guard", {17, 21, 23}}, {30, "Lady guard", {19, 14}}, {32, "Bowman", {14}},
    {33, "First bow, Crossbow", {14, 15}}, {34, "Yellow Turban trooper", {16, 20, 22, 14, 15}}, {35, "Yellow Turban captain", {17, 21, 23}},
};
// Groups: 1 standing and running, 2 attacks, 3 guarding, 4 on horseback, 5 bow and crossbow, 6 jumping, 7 hit and falling, 8 defeated, 9 others. Numbers: hexadecimal.
constexpr MoveName kMoves[] = {
    {1, "Standing", "00 78-7a"}, {1, "Running", "05"}, {1, "Setting off", "01-04"}, {3, "Guarding", "06"}, {3, "Step while guarding", "07-0a"},
    {3, "Slow step while guarding", "70-73"}, {3, "Hit on the guard", "10"}, {3, "Guard broken", "31"}, {6, "Jump", "0b-0d"}, {6, "Landing", "0e"},
    {6, "Hard landing", "0f"}, {7, "Light hit", "11-16"}, {7, "Dizzy", "1f 20 33 34"}, {7, "Knocked into the air", "21-26 32"}, {7, "Thrown against a wall", "27 28"},
    {7, "Falling", "29 2a"}, {7, "Hitting the ground", "2b-2e"}, {7, "Lying on the back", "2f"}, {7, "Lying on the front", "30"}, {7, "Getting up from the back", "35 36"},
    {7, "Getting up from the front", "37 38"}, {8, "Dying", "17-1e 74-77"}, {5, "Drawing", "43"}, {5, "Aiming", "44"}, {5, "Putting it away", "45"},
    {5, "Walking while aiming", "46-49"}, {5, "Shooting", "4a-4e"}, {4, "Mounting", "4f 50"}, {4, "Sitting", "51"}, {4, "Getting off", "52"}, {4, "Setting off", "53"},
    {4, "Turning round", "54"}, {4, "Turning left", "55"}, {4, "Turning right", "56"},
    {4, "Galloping", "57"}, {4, "Guarding", "58"}, {4, "Walking while guarding", "59"}, {4, "Stopping", "5a"}, {4, "Rearing up", "5b"}, {4, "Hit", "5c 5d"}, {4, "Falling off", "5e 5f"}, {4, "Attack", "90-93"},
    {4, "Charge attack", "94-98"}, {4, "Musou attack", "99-9b"}, {9, "Crossed weapons", "67-6e"}, {2, "Attack", "80-83"}, {2, "Charge attack", "84-87"},
    {2, "Attack out of the guard", "88"}, {2, "Running attack", "89"}, {2, "Jump attack", "8a-8c"}, {2, "Musou attack: start", "8d"}, {2, "Musou attack", "9c 9e"},
    {2, "Musou attack: end", "8e"},
};
constexpr const char* kHorseMoves[] = {
    "Standing", "Standing 2", "Standing 3", "Setting off", "Turning round", "Turning left", "Turning right", "Galloping", "Stopping", "Rearing up", "Stepping", "Stepping 2",
    "Stepping 3", "Stepping 4",
};
constexpr const char* kFaces[] = {
    "Glance", "Mouth", "Brows", "Blink",
};
constexpr const char* kPoses[] = {
    "Ready", "Victory", "After the victory", "Defeat", "After the defeat",
};
constexpr const char* kItems[] = {
    "Life +50", "Life +100", "Life +200", "Life +400", "Arrows +5", "Arrows +10", "Arrows +15", "Arrows +20", "Attack +1", "Attack +2", "Attack +4", "Attack +8",
    "Defence +1", "Defence +2", "Defence +4", "Defence +8", "Longest life +10", "Musou +400", "Hua Tuo's medicine", "Power for a while 1", "Power for a while 2",
    "Power for a while 3", "Attack +10", "Merit +2000", "Memory card: save the battle",
};
constexpr const char* kFilm[] = {
    "Ma Chao", "Zhang Fei", "Zhang Jiao", "Zhang Liao", "Diao Chan", "Zhao Yun", "Yuan Shao", "Xiahou Yuan", "Xiahou Dun", "Gan Ning", "Guan Yu", "Huang Zhong",
    "Zhuge Liang", "Xu Zhu", "Jiang Wei", "Lu Xun", "Lu Bu", "Lu Meng", "Liu Bei", "Sima Yi", "Sun Shang Xiang", "Zhou Yu", "Sun Jian", "Sun Quan", "Cao Cao", "Taishi Ci",
    "Dian Wei", "Dong Zhuo", "Soldier", "The blue general", "Lady guard", "Zhang Fei's spear", "Lu Bu's halberd", "Dian Wei's axe", "Cao Cao's sword",
    "Sun Shang Xiang's ring", "Xiahou Dun's sword", "Zhou Yu's sword", "Lu Xun's sword 1", "Lu Xun's sword 2", "Zhao Yun's spear", "Guan Yu's glaive", "Xu Zhu's club",
    "Spear 1", "Spear 2", "Sword 1", "Sword 2", "Sword 3", "Zhuge Liang's fan", "Diao Chan's mace 1", "Diao Chan's mace 2", "Taishi Ci's rod", "Halberd 2",
};
// (from number 62 on)
constexpr const char* kFilmScenery[] = {
    "Sky", "Tree 1", "Cauldron", "Ground 1", "Autumn tree 1", "Ground 2", "Ground 3", "Tree 2", "Round tent", "Stone floor", "Tree 3", "Banner of Wei", "Ground 4",
    "Sailing boat", "House on a deck", "Plank deck", "Golden lamp", "Red carpet", "Grass 1", "Row of bushes", "Grass 2", "Tree 4", "Autumn tree 2", "Thin pole", "Arrow",
};
// The officers with painted pictures, in the order of the film and of the disc.
constexpr const char* kPainted[] = {
    "Ma Chao", "Zhang Fei", "Zhang Liao", "Xiahou Yuan", "Xiahou Dun", "Gan Ning", "Guan Yu", "Huang Zhong", "Zhuge Liang", "Xu Zhu", "Jiang Wei", "Lu Xun", "Lu Meng",
    "Liu Bei", "Sima Yi", "Sun Shang Xiang", "Zhou Yu", "Sun Jian", "Sun Quan", "Cao Cao", "Taishi Ci", "Dian Wei", "Zhao Yun", "Yuan Shao",
};
constexpr const char* kSides[] = {
    "Imperial Forces", "Yellow Turbans", "Allied Forces", "Dong Zhuo", "Cao Cao", "Yuan Shao", "Liu Bei", "Sun Quan", "Sun Jian",
};
constexpr const char* kJapan[][2] = {
    {"Notice: not finished yet", "Left over from the Japanese original: \"This software is still being made...\""},
    {"Advertisement", "Left over from the Japanese original: \"On sale 3 August\""},
};
constexpr Drawing kDrawings[] = {
    {"pictures", "title/title.picture", "Title"}, {"pictures", "title/game-over.picture", "Game over"}, {"pictures", "choosing/china.picture", "Map of China"},
    {"pictures", "choosing/stage-1.picture", "Yellow Turban Rebellion"}, {"pictures", "choosing/stage-2.picture", "Hu Lao Gate"}, {"pictures", "choosing/stage-3.picture", "Guan Du"},
    {"pictures", "choosing/stage-4.picture", "Chang Ban"}, {"pictures", "choosing/stage-5.picture", "Chi Bi"}, {"pictures", "choosing/stage-6.picture", "He Fei"},
    {"pictures", "choosing/stage-7.picture", "Yi Ling"}, {"pictures", "choosing/stage-8.picture", "Wu Zhang Plains"}, {"pictures", "maps/stage-1.picture", "Map: Yellow Turban Rebellion"},
    {"pictures", "maps/stage-2.picture", "Map: Hu Lao Gate"}, {"pictures", "maps/stage-3.picture", "Map: Guan Du"}, {"pictures", "maps/stage-4.picture", "Map: Chang Ban"},
    {"pictures", "maps/stage-5.picture", "Map: Chi Bi"}, {"pictures", "maps/stage-6.picture", "Map: He Fei"}, {"pictures", "maps/stage-7.picture", "Map: Yi Ling"},
    {"pictures", "maps/stage-8.picture", "Map: Wu Zhang Plains"}, {"pictures", "maps/stage-9.picture", "Map: Yi Ling, second"},
    {"pictures", "options/portrait-1.picture", "Zhang Fei, portrait"}, {"pictures", "options/portrait-2.picture", "Zhang Liao, portrait"},
    {"pictures", "options/portrait-3.picture", "Xiahou Yuan, portrait"}, {"pictures", "options/portrait-4.picture", "Xiahou Dun, portrait"},
    {"pictures", "options/portrait-5.picture", "Gan Ning, portrait"}, {"pictures", "options/portrait-6.picture", "Guan Yu, portrait"},
    {"pictures", "options/portrait-7.picture", "Huang Zhong, portrait"}, {"pictures", "options/portrait-8.picture", "Zhuge Liang, portrait"},
    {"pictures", "options/portrait-0.pack", "Ma Chao, portrait"}, {"pictures", "gaps", ""}, {"pictures", "options/show", "Tokyo Game Show notice"},
    {"pictures", "options/trial.picture", "Test picture"}, {"pictures", "options/screen.pack", "Option screen"}, {"pictures", "choosing/banners.picture", "Banners of the armies"},
    {"pictures", "effects/far-soldiers.picture", "Far soldiers"}, {"effects", "effects/fire.picture", "Fire"}, {"effects", "effects/smoke.picture", "Smoke"},
    {"effects", "effects/spray.picture", "Spray"}, {"effects", "effects/charging.picture", "Charging up"}, {"effects", "effects/hit.picture", "Hit"},
    {"effects", "effects/guarded.picture", "Hit on the guard"}, {"effects", "effects/turned-aside.picture", "Blow turned aside"}, {"effects", "effects/crossed.picture", "Crossed weapons"},
    {"effects", "effects/glow-ring-.picture", "Ring of fire"}, {"effects", "people/glow-flame-.picture", "Flame"}, {"effects", "effects/glow-flash-.picture", "Flash"},
    {"effects", "effects/spark.picture", "Spark"}, {"effects", "effects/dizzy.picture", "Star of the dizzy"}, {"effects", "effects/star.picture", "Star"},
    {"effects", "effects/snowflake.picture", "Snowflake"}, {"effects", "effects/sun.picture", "Sun"}, {"effects", "choosing/clouds-1.picture", "Clouds 1"},
    {"effects", "choosing/clouds-2.picture", "Clouds 2"}, {"effects", "choosing/clouds-3.picture", "Clouds 3"}, {"effects", "signs/clouds.picture", "Clouds 4"},
    {"effects", "signs/display.picture", "Battle display"}, {"effects", "choosing/stage-names.picture", "Names of the stages"}, {"effects", "title/menu-1.picture", "Title menu 1"},
    {"effects", "title/menu-2.picture", "Title menu 2"}, {"effects", "title/menu-3.picture", "Title menu 3"}, {"effects", "title/menu-4.picture", "Title menu 4"},
    {"effects", "title/menu-5.picture", "Title menu 5"}, {"effects", "signs/stages.lettering", "Stage title"}, {"effects", "signs/battles.lettering", "Battle title"},
    {"effects", "signs/triumphant.lettering", "Triumphant"}, {"effects", "signs/routed.lettering", "Routed"}, {"effects", "signs/defeated.lettering", "Defeated"},
    {"effects", "options/letters.picture", "Letters"},
};
