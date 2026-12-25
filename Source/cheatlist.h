// Triches (page "Cheats" du menu Controller). La plupart existent dans la console du jeu (commande "cheat", OpenLevels...) ;
// les autres maintiennent une valeur en memoire. Rien n'est ecrit dans dtspad.ini : tout est a "No" a chaque lancement.
// Le menu (fil de la manette) ne fait que deposer des ordres ; ChFrame() les applique sur le fil du jeu, jeu repris.
enum { CH_GOD, CH_INVIS, CH_SILENT, CH_AI, CH_UNIFORM, CH_SPY, CH_AMMO, CH_BREATH, CH_STEADY, CH_WEIGHT, CH_CARS, CH_MINES, CH_HUD, N_TOG,
       CH_HEAL = N_TOG, CH_GIVE, CH_NEXTCAR, CH_MARK, CH_BACK, CH_LEVELS, CH_DONE, N_CH };
struct Cheat { const char *name, *h1, *h2; };
static const Cheat g_ch[N_CH] = {
    { "God mode", "No damage.", "" },
    { "Invisible", "Nobody sees you.", "" },
    { "Silent", "Nobody hears your noises.", "" },
    { "AI disabled", "Everyone else stops thinking and reacting.", "" },
    { "Always in uniform", "You count as wearing a uniform, whatever your clothes.", "" },
    { "Perfect disguise", "Your disguise is never questioned.", "" },
    { "Infinite ammo", "The magazine of your firearms stays full.", "" },
    { "Infinite breath", "Holding your breath in the scope never runs out.", "" },
    { "Steady scope", "The scope no longer sways.", "" },
    { "No weight limit", "Carry as much as you want. The number of pockets stays the same.", "" },
    { "All vehicles usable", "Also opens the vehicles the mission keeps locked.", "Some are locked for a reason: the mission may not expect it." },
    { "No minefield", "The mines around the airfield (Lightning) no longer go off.", "They blow up vehicles too, and god mode only protects you." },
    { "Hide the HUD", "Nothing on screen but the game, for screenshots.", "" },
    { "Refill health", "Back to full health.", "" },
    { "Give", "LB / RB: choose. A: put one in your pockets, several presses for several.", "" },
    { "Go to the next vehicle", "Next to the nearest vehicle, then the one after it at each press.", "Remember this place first: the vehicle may be somewhere awkward." },
    { "Remember this place", "Keeps your position, until the end of the mission.", "" },
    { "Return to that place", "Back to the position you kept.", "" },
    { "Unlock all missions", "Every mission in Select Mission. Your profile may keep them unlocked.", "Press A twice to confirm." },
    { "Complete the mission", "Ends the current mission as a success.", "Press A twice to confirm." } };
struct Gift { const char *name, *lua; };
#define POUCH(n, c) "Actor.PutEmptyPouch(Level.GetPlayer(),\"" n "\",\"" c "\")"
static const Gift g_gift[] = {
    { "Medikit", POUCH("medikit", "Equipment") }, { "F-1 grenade", POUCH("f1", "Weapon") }, { "Smoke grenade", POUCH("Smoke", "Weapon") }, { "Lockpick", POUCH("lockpick", "Equipment") },
    { "Binoculars", POUCH("binocular", "Equipment") }, { "Garrotte", POUCH("fiberwire", "Weapon") }, { "Chloroform", POUCH("chloroform", "Weapon") }, { "Dynamite", POUCH("Dynamite", "Weapon") },
    { "PMK-40 mine", POUCH("Pmk40", "Weapon") }, { "Wire cutters", POUCH("Wirecut", "Equipment") }, { "Mosin magazine", "Actor.PutWeaponAmmo(Level.GetPlayer(),\"Mosin\")" },
    // epaule libre seulement : le jeu ne prevoit pas de remplacer une arme de cette facon
    { "Mosin sniper rifle", "Actor.PutWeapon(Level.GetPlayer(),Actor.WEAPON_SLOT_MACHINEGUN,Level.CreateItem(\"MosinSniper\",\"Weapon\"))" } };
enum { N_GIFT = sizeof g_gift / sizeof g_gift[0], G_RIFLE = N_GIFT - 1 };
static volatile bool g_chOn[N_TOG]; static volatile LONG g_chDo, g_chGive[N_GIFT]; static volatile int g_chGift, g_chSure = -1; static int g_chSt;
static void Say(const char *t);
