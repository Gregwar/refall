    // {world, {on, the tint (or the first color), the second one, how it runs, a dark line at the pieces' limits (0.72), how it is drawn}}
    // The others take the hue of their rings (droprings.inc, else their HUD's accent, each variant's own).
    {"LIMBO", {false}}, {"MARBLES", {false}}, {"MIRROR", {false}}, // (as they are)
    {"ABYSS:CYAN LANTERN", {true, {0.36f, 0.60f, 1.00f}}},
    {"ARCHITECT:RIVIERA", {true, {1.00f, 0.76f, 0.12f}}},                           // its cranes
    {"BAUHAUS:DESSAU", {true, {0.25f, 0.42f, 0.94f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"BAUHAUS:NACHT", {true, {1.00f, 0.72f, 0.11f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"BIOME:CALM NOON", {true, {0.16f, 0.65f, 1.00f}}},
    {"BLUEPRINT:CYANOTYPE", {true, {0.95f, 0.97f, 1.00f}}},                         // white chalk
    {"BRICKS:CLASSIC", {true, {1.00f, 0.79f, 0.16f}}},                              // one box of yellow bricks
    {"BRUTALIST:MIDDAY", {true, {0.95f, 0.45f, 0.16f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // terracotta in the sun
    {"CELESTIAL OCEAN:FIRST LIGHT", {true, {1.00f, 0.42f, 0.27f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // its nebula's heart
    {"CELESTIAL OCEAN:ICE MOON", {true, {0.08f, 0.84f, 0.77f}}},
    {"CELESTIAL OCEAN:MIDNIGHT", {true, {0.44f, 0.55f, 1.00f}}},
    {"CELESTIAL OCEAN:RED GIANT", {true, {1.00f, 0.60f, 0.20f}}},
    {"CITY:SNOWFALL", {true, {1.00f, 0.69f, 0.24f}}},                               // every window lit
    {"CORAL REEF:LAGOON", {true, {1.00f, 0.54f, 0.45f}}},                           // coral
    {"CRYSTAL CAVE:GEODE", {true, {0.63f, 0.42f, 1.00f}}},                          // all amethyst
    {"DIORAMA:MEADOW COVE", {true, {0.12f, 0.78f, 0.73f}}},                         // a turquoise glaze
    {"DOCKS:SODIUM DUSK", {true, {0.13f, 0.69f, 0.96f}}},
    {"ELECTRON:GRAPHITE", {true, {0.25f, 0.62f, 0.90f}}},
    {"FLUO:BLACKLIGHT", {true, {0.20f, 0.90f, 0.23f}}},                             // a fluorescent green
    {"FRACTAL:SUNSHINE", {true, {1.00f, 0.81f, 0.18f}}},
    {"GARDEN:SPRING DAY", {true, {0.93f, 0.35f, 0.62f}}},                           // all in blossom
    {"GIANT TREE:MEADOW", {true, {1.00f, 0.47f, 0.71f}}},                           // all in blossom
    {"GLACIER:AURORA", {true, {0.30f, 0.78f, 1.00f}, {0.68f, 0.54f, 1.00f}, DropTint::UP}}, // from its ice to the night
    {"GLOWING FOREST:FOXFIRE", {true, {0.18f, 0.77f, 0.92f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GLOW}}, // its foxfire
    {"HEAT:IRONBOW", {true, {1.00f, 0.77f, 0.18f}, {0.93f, 0.25f, 0.56f}, DropTint::UP, 0.72f, DropTint::Look::CALM}}, // the hottest at its foot
    {"ISLANDS:LAGOON", {true, {1.00f, 0.82f, 0.23f}}},                              // the sun
    {"KINTSUGI:NERO & GOLD", {true, {1.00f, 0.73f, 0.20f}}},                        // all gold
    {"LANTERNS:MIDNIGHT", {true, {1.00f, 0.63f, 0.20f}}},                           // every lantern lit
    {"LASER SHOW:BLUE", {true, {0.25f, 0.55f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GLOW}},
    {"LASER SHOW:GREEN", {true, {0.13f, 0.78f, 0.31f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GLOW}},
    {"LASER SHOW:RED", {true, {0.63f, 0.44f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GLOW}},
    {"LIBRARY:GOLDEN HOUR", {true, {0.14f, 0.75f, 0.49f}}},                         // green leather
    {"LIGHTSOURCE:TUNGSTEN", {true, {1.00f, 0.65f, 0.17f}}},
    {"LOST PANDA:LANTERN", {true, {0.58f, 0.84f, 0.18f}}},                          // bamboo
    {"MANGA:AI", {true, {0.25f, 0.42f, 0.94f}}},
    {"MANGA:NEWSPRINT", {true, {0.93f, 0.45f, 0.12f}}},
    {"MANGA:SHONEN", {true, {1.00f, 0.54f, 0.04f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // one spot color
    {"MANGA:YORU", {true, {0.51f, 0.60f, 1.00f}}},
    {"MEGACITY:TWILIGHT", {true, {0.13f, 0.75f, 0.96f}}},                           // its neon
    {"MYCELIUM:GLACIER", {true, {0.17f, 0.77f, 0.96f}}},
    {"NEON:NOCTURNE", {true, {0.12f, 0.85f, 0.78f}}},
    {"NOTEPAD:FELT PENS", {true, {0.39f, 0.53f, 0.98f}}},                           // one pen
    {"ORBITAL STATION:BLUE MARBLE", {true, {0.13f, 0.72f, 0.88f}}},
    {"ORIGAMI:KAMI", {true, {1.00f, 0.36f, 0.61f}, {1.00f, 0.71f, 0.23f}, DropTint::UP, 0.75f}}, // one sheet, folded: from pink to gold
    {"PINK VIBE:BLUSH", {true, {0.96f, 0.94f, 0.96f}}},                             // white
    {"PIXEL:CHERRY HILLS", {true, {0.55f, 0.36f, 0.96f}}},
    {"PIXEL:EMBER PEAKS", {true, {1.00f, 0.89f, 0.31f}}},                           // white hot
    {"PIXEL:JADE FALLS", {true, {0.18f, 0.86f, 0.55f}}},                            // jade
    {"PIXEL:NEON CITY", {true, {0.12f, 0.86f, 1.00f}}},
    {"PIXEL:PINE DUSK", {true, {0.51f, 0.69f, 1.00f}}},                             // moonlight
    {"PIXEL:RED CANYON", {true, {0.95f, 0.94f, 1.00f}}},                            // all white
    {"PIXEL:SEA CLIFFS", {true, {1.00f, 0.84f, 0.25f}}},
    {"PIXEL:SNOW PEAKS", {true, {0.29f, 0.50f, 1.00f}}},
    {"PLANKS:PINE", {true, {0.18f, 0.68f, 0.53f}}},                                 // one coat of paint
    {"POLAR NIGHT:EMERALD", {true, {0.13f, 0.88f, 0.64f}, {0.72f, 0.53f, 1.00f}, DropTint::UP}}, // an aurora
    {"PRISM:CRYSTAL", {true, {0.07f, 0.74f, 0.96f}, {1.00f, 0.31f, 0.68f}, DropTint::ACROSS}}, // the light split
    {"RAIN:NEON STREET", {true, {0.18f, 0.85f, 1.00f}}},                            // a cyan sign
    {"RAINY WINDOW:SODIUM", {true, {1.00f, 0.71f, 0.21f}}},                         // its street lamps
    {"RECYCLE:PORCELAIN", {true, {0.24f, 0.81f, 0.45f}}},                           // sorted, all green
    {"RISOGRAPH:FLUO PINK & BLUE", {true, {0.98f, 0.36f, 0.65f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // one ink
    {"RUINS:MAYA", {true, {0.22f, 0.76f, 0.42f}}},                                  // jade
    {"SHADOW:CINEMA", {true, {0.39f, 0.47f, 1.00f}, {1.00f, 0.35f, 0.65f}, DropTint::ACROSS, 0.00f}}, // two gels
    {"SKY WHALE:DUSK", {true, {1.00f, 0.53f, 0.74f}}},
    {"SMOKE:TUNGSTEN", {true, {0.71f, 0.38f, 1.00f}}},
    {"SONAR:TRENCH", {true, {0.18f, 0.77f, 0.71f}}},
    {"SUMI:AIZOME & OCHRE", {true, {0.86f, 0.57f, 0.12f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:MATCHA & RUST", {true, {0.41f, 0.66f, 0.20f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:MURASAKI & GOLD", {true, {0.60f, 0.35f, 0.82f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:SEPIA & CELADON", {true, {0.20f, 0.67f, 0.54f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:SUMI & SHU", {true, {0.35f, 0.49f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // an indigo ink, flooded
    {"SUMI:YORU & GOLD", {true, {1.00f, 0.73f, 0.24f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SWISS POSTER:ALPINE VILLAGE", {true, {0.11f, 0.40f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // the blue of its coaches
    {"TERRARIUM:MOSS", {true, {0.47f, 0.86f, 0.13f}}},                              // young shoots
    {"TIDE POOL:MORNING", {true, {0.08f, 0.80f, 0.74f}}},
    {"TILES:BYZANTINE", {true, {0.23f, 0.49f, 1.00f}}},                             // lapis
    {"TOPOGRAPHY:SWISS", {true, {0.18f, 0.48f, 0.29f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // its forests
    {"VANILLA:BLUSH", {true, {0.86f, 0.14f, 0.44f}}},
    {"VANILLA:COBALT", {true, {1.00f, 0.88f, 0.12f}}},                              // a poster's yellow
    {"VANILLA:DAYLIGHT", {true, {0.43f, 0.24f, 1.00f}}},
    {"VANILLA:EMBER", {true, {1.00f, 0.63f, 0.07f}}},
    {"VANILLA:FERN", {true, {0.64f, 0.86f, 0.16f}}},
    {"VANILLA:FROST", {true, {0.11f, 0.36f, 0.94f}}},
    {"VANILLA:LAGOON", {true, {0.08f, 0.86f, 0.80f}}},
    {"VANILLA:MIDNIGHT", {true, {0.98f, 0.29f, 0.78f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}},
    {"VANILLA:ONYX", {true, {0.96f, 0.96f, 0.99f}}},                                // white on black
    {"VANILLA:PAPER", {true, {0.20f, 0.20f, 0.23f}}},                               // all ink
    {"VANILLA:PLUM", {true, {0.81f, 0.36f, 1.00f}}},
    {"VANILLA:SAGE", {true, {0.06f, 0.60f, 0.36f}}},
    {"VANILLA:SLATE", {true, {0.45f, 0.67f, 1.00f}}},
    {"VECTOR:MORPHO", {true, {0.10f, 0.60f, 0.94f}, vec3(-1.f), DropTint::TINT, 0.75f, DropTint::Look::GLOW}},
    {"WATERCOLOR:TURNER SUNSET", {true, {0.60f, 0.36f, 0.85f}, {0.97f, 0.57f, 0.18f}, DropTint::UP, 0.00f}}, // a sunset wash
    {"WHITE ROOM:GALLERY", {true, {1.00f, 0.42f, 0.15f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // its one accent
