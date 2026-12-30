    // {world, {on, the tint (or the first color), the second one, how it runs, a dark line at the pieces' limits (0.72), drawn in light}}
    // The others take the hue of their rings (droprings.inc, else their HUD's accent, each variant's own).
    {"LIMBO", {false}}, {"MARBLES", {false}}, {"MIRROR", {false}}, // (as they are)
    {"ARCHITECT", {true, {1.00f, 0.76f, 0.12f}}},                                   // its cranes
    {"BAUHAUS:DESSAU", {true, {0.25f, 0.42f, 0.94f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"BAUHAUS:NACHT", {true, {1.00f, 0.72f, 0.11f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"BLUEPRINT", {true, {1.00f, 0.77f, 0.23f}}},                                   // a yellow pencil
    {"BRUTALIST", {true, {1.00f, 0.54f, 0.25f}}},                                   // terracotta in the sun
    {"CELESTIAL OCEAN:FIRST LIGHT", {true, {1.00f, 0.50f, 0.35f}}},                 // its nebula's heart
    {"CELESTIAL OCEAN:MIDNIGHT", {true, {0.44f, 0.55f, 1.00f}}},
    {"CELESTIAL OCEAN:RED GIANT", {true, {1.00f, 0.60f, 0.20f}}},
    {"CELESTIAL OCEAN:ICE MOON", {true, {0.08f, 0.84f, 0.77f}}},
    {"CITY", {true, {1.00f, 0.69f, 0.24f}}},                                        // every window lit
    {"CORAL REEF", {true, {1.00f, 0.54f, 0.45f}}},                                  // coral
    {"DIORAMA", {true, {0.12f, 0.78f, 0.73f}}},                                     // a turquoise glaze
    {"DOCKS", {true, {0.13f, 0.69f, 0.96f}}},
    {"FLUO", {true, {0.20f, 0.90f, 0.23f}}},                                        // a fluorescent green
    {"FRACTAL:SUNSHINE", {true, {1.00f, 0.75f, 0.20f}}},
    {"GARDEN", {true, {0.93f, 0.35f, 0.62f}}},                                      // all in blossom
    {"GIANT TREE", {true, {1.00f, 0.47f, 0.71f}}},                                  // all in blossom
    {"GLACIER", {true, {0.30f, 0.78f, 1.00f}, {0.68f, 0.54f, 1.00f}, DropTint::UP}}, // from its ice to the night
    {"GLOWING FOREST:FOXFIRE", {true, {0.18f, 0.77f, 0.92f}, vec3(-1.f), DropTint::TINT, 0.00f, true}}, // its foxfire
    {"HEAT:IRONBOW", {true, {1.00f, 0.77f, 0.18f}, {0.93f, 0.25f, 0.56f}, DropTint::UP}}, // the hottest at its foot
    {"KINTSUGI", {true, {1.00f, 0.73f, 0.20f}}},                                    // all gold
    {"LANTERNS", {true, {1.00f, 0.63f, 0.20f}}},                                    // every lantern lit
    {"LASER SHOW:GREEN", {true, {0.13f, 0.78f, 0.31f}, vec3(-1.f), DropTint::TINT, 0.00f, true}},
    {"LASER SHOW:RED", {true, {0.63f, 0.44f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f, true}},
    {"LASER SHOW:BLUE", {true, {0.25f, 0.55f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f, true}},
    {"LIBRARY:GOLDEN HOUR", {true, {0.63f, 0.52f, 1.00f}}},
    {"LOST PANDA", {true, {0.58f, 0.84f, 0.18f}}},                                  // bamboo
    {"MANGA", {true, {1.00f, 0.54f, 0.04f}}},                                       // one spot color
    {"MANGA:AI", {true, {0.25f, 0.42f, 0.94f}}},
    {"MANGA:YORU", {true, {0.51f, 0.60f, 1.00f}}},
    {"MANGA:NEWSPRINT", {true, {0.93f, 0.45f, 0.12f}}},
    {"MEGACITY", {true, {0.13f, 0.75f, 0.96f}}},                                    // its neon
    {"NEON", {true, {0.12f, 0.85f, 0.78f}}},
    {"ORIGAMI:KAMI", {true, {1.00f, 0.36f, 0.61f}, {1.00f, 0.71f, 0.23f}, DropTint::UP, 0.75f}}, // one sheet, folded: from pink to gold
    {"PINK VIBE", {true, {1.00f, 0.30f, 0.64f}}},
    {"PIXEL", {true, {1.00f, 0.35f, 0.53f}}},
    {"PIXEL:NEON CITY", {true, {0.12f, 0.84f, 0.77f}}},
    {"PIXEL:SNOW PEAKS", {true, {0.29f, 0.49f, 0.97f}}},
    {"PIXEL:SEA CLIFFS", {true, {1.00f, 0.56f, 0.24f}}},
    {"PIXEL:JADE FALLS", {true, {1.00f, 0.71f, 0.18f}}},
    {"PIXEL:EMBER PEAKS", {true, {1.00f, 0.60f, 0.14f}}},
    {"POLAR NIGHT", {true, {0.13f, 0.88f, 0.64f}, {0.72f, 0.53f, 1.00f}, DropTint::UP}}, // an aurora
    {"PRISM", {true, {0.07f, 0.74f, 0.96f}, {1.00f, 0.31f, 0.68f}, DropTint::ACROSS}}, // the light split
    {"RISOGRAPH:FLUO PINK & BLUE", {true, {0.98f, 0.36f, 0.65f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // one ink
    {"SHADOW", {true, {0.39f, 0.47f, 1.00f}, {1.00f, 0.35f, 0.65f}, DropTint::ACROSS, 0.00f}}, // two gels
    {"SKY WHALE", {true, {1.00f, 0.53f, 0.74f}}},
    {"SMOKE:TUNGSTEN", {true, {0.71f, 0.38f, 1.00f}}},
    {"SUMI", {true, {0.35f, 0.49f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.00f}},     // an indigo ink, flooded
    {"SUMI:AIZOME & OCHRE", {true, {0.86f, 0.57f, 0.12f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:SEPIA & CELADON", {true, {0.20f, 0.67f, 0.54f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:MURASAKI & GOLD", {true, {0.60f, 0.35f, 0.82f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:MATCHA & RUST", {true, {0.41f, 0.66f, 0.20f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:YORU & GOLD", {true, {1.00f, 0.73f, 0.24f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SWISS POSTER", {true, {1.00f, 0.48f, 0.13f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"TERRARIUM:MOSS", {true, {0.47f, 0.86f, 0.13f}}},                              // young shoots
    {"TIDE POOL", {true, {0.08f, 0.80f, 0.74f}}},
    {"TILES:BYZANTINE", {true, {0.96f, 0.69f, 0.16f}}},                             // all gold
    {"TOPOGRAPHY:SWISS", {true, {1.00f, 0.50f, 0.22f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // the ink of its contours
    {"VANILLA:MIDNIGHT", {true, {1.00f, 0.36f, 0.80f}}},
    {"VECTOR:MORPHO", {true, {0.10f, 0.60f, 0.94f}, vec3(-1.f), DropTint::TINT, 0.75f, true}},
    {"WATERCOLOR:TURNER SUNSET", {true, {0.60f, 0.36f, 0.85f}, {0.97f, 0.57f, 0.18f}, DropTint::UP, 0.00f}}, // a sunset wash
    {"ABYSS:CYAN LANTERN", {true, {0.36f, 0.60f, 1.00f}}},
    {"RECYCLE:PORCELAIN", {true, {0.24f, 0.81f, 0.45f}}},                           // sorted, all green
    {"BRICKS:CLASSIC", {true, {1.00f, 0.79f, 0.16f}}},                              // one box of yellow bricks
