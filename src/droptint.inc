    // {world, {on, the tint (or the first color), the second one, how it runs, a dark line at the pieces' limits (0.72), how it is drawn, a row slides out, how many others, the others: one drawn for each drop}}
    // The others take the hue of their rings (droprings.inc, else their HUD's accent, each variant's own).
    {"LIMBO", {false}}, {"MARBLES", {false}}, {"MIRROR", {false}}, {"LASER SHOW", {false}}, {"GARDEN", {false}}, {"HEAT", {false}}, {"RECYCLE", {false}}, {"SMOKE", {false}}, {"DIORAMA", {false}}, {"WHITE ROOM", {false}}, {"LIBRARY", {false}}, // (as they are: their drop is plain enough, or their blocks already change in it)
    {"ABYSS:CORAL GHOST", {true, {0.96f, 0.93f, 0.96f}}},                           // ghosts
    {"ABYSS:CYAN LANTERN", {true, {0.36f, 0.60f, 1.00f}}},
    {"ABYSS:VIOLET VEIL", {true, {0.75f, 0.47f, 1.00f}}},
    {"ARCHITECT:RIVIERA", {true, {1.00f, 0.76f, 0.12f}}},                           // its cranes
    {"BAUHAUS:DESSAU", {true, {0.12f, 0.12f, 0.13f}, {0.94f, 0.68f, 0.00f}, DropTint::POSTER, 0.00f}}, // a poster in yellow and black
    {"BAUHAUS:MOHOLY", {true, {0.16f, 0.49f, 0.71f}, {0.94f, 0.71f, 0.16f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}}, // the blue and the yellow of its picture
    {"BAUHAUS:NACHT", {true, {1.00f, 0.72f, 0.11f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"BIOME:CALM NOON", {true, {0.48f, 0.80f, 1.00f}}},                             // a light sky
    {"BIOME:OCHRE HAZE", {true, {1.00f, 0.96f, 0.78f}}},                            // its pale sun
    {"BIOME:RED EARTH DUSK", {true, {1.00f, 0.96f, 0.78f}}},                        // its pale sun
    {"BIOME:SAVANNA NOON", {true, {0.26f, 0.68f, 0.94f}}},
    {"BLUEPRINT:CAD", {true, {0.40f, 0.82f, 0.98f}}},                               // the light blue of its sheet
    {"BLUEPRINT:CYANOTYPE", {true, {0.95f, 0.97f, 1.00f}}},                         // white chalk
    {"BLUEPRINT:DIAZO", {true, {0.95f, 0.94f, 1.00f}}},
    {"BLUEPRINT:SLATE", {true, {0.56f, 0.90f, 0.77f}}},
    {"BRICKS:CLASSIC", {true, {1.00f, 0.79f, 0.16f}}},                              // one box of yellow bricks
    {"BRICKS:EARTH", {true, {0.56f, 0.82f, 0.35f}}},
    {"BRICKS:NIGHT", {true, {0.52f, 0.57f, 1.00f}}},
    {"BRICKS:SLATE", {true, {0.95f, 0.96f, 0.98f}}},
    {"BRICKS:SORBET", {true, {1.00f, 0.50f, 0.66f}}},                               // the pink of its frame
    {"BRUTALIST:MIDDAY", {true, {0.95f, 0.45f, 0.16f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // terracotta in the sun
    {"BRUTALIST:MORNING", {true, {1.00f, 0.75f, 0.18f}}},
    {"CELESTIAL OCEAN:FIRST LIGHT", {true, {1.00f, 0.42f, 0.27f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // its nebula's heart
    {"CELESTIAL OCEAN:RED GIANT", {true, {1.00f, 0.60f, 0.20f}}},
    {"CITY:BLUE HOUR", {true, {1.00f, 0.82f, 0.30f}}},
    {"CITY:FOG", {true, {0.37f, 0.88f, 0.64f}}},
    {"CITY:MIDNIGHT", {true, {0.35f, 0.72f, 1.00f}}},
    {"CITY:SNOWFALL", {true, {1.00f, 0.69f, 0.24f}}},                               // every window lit
    {"CORAL REEF:LAGOON", {true, {1.00f, 0.54f, 0.45f}}},                           // coral
    {"CRYSTAL CAVE:GEODE", {true, {1.00f, 0.82f, 0.16f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // the yellow of its crystals
    {"DOCKS:AFTERGLOW", {true, {0.95f, 0.96f, 0.98f}}},
    {"DOCKS:BLUE HOUR", {true, {1.00f, 0.78f, 0.15f}}},
    {"DOCKS:DAWN", {true, {0.56f, 0.69f, 1.00f}}},
    {"DOCKS:NIGHT SHIFT", {true, {0.71f, 0.94f, 0.18f}}},
    {"DOCKS:NORTH SEA", {true, {1.00f, 0.60f, 0.50f}}},                             // the coral of its lights
    {"DOCKS:SODIUM DUSK", {true, {0.13f, 0.69f, 0.96f}}},
    {"ELECTRON:GRAPHITE", {true, {0.25f, 0.62f, 0.90f}}},
    {"FLUO:BLACKLIGHT", {true, {0.20f, 0.90f, 0.23f}}},                             // a fluorescent green
    {"FLUO:CONCRETE", {true, {1.00f, 0.93f, 0.16f}}},
    {"FLUO:NIGHT BLUE", {true, {0.78f, 1.00f, 0.16f}}},
    {"FRACTAL:APRICOT", {true, {0.25f, 0.80f, 0.86f}}},
    {"FRACTAL:SUNSHINE", {true, {1.00f, 0.81f, 0.18f}}},
    {"GIANT TREE:CANDY", {true, {0.56f, 0.42f, 1.00f}, {1.00f, 0.52f, 0.80f}, DropTint::RISING}}, // violet, up to its blossom
    {"GIANT TREE:MEADOW", {true, {1.00f, 0.47f, 0.71f}}},                           // all in blossom
    {"GLACIER:AURORA", {true, {0.30f, 0.78f, 1.00f}, {0.68f, 0.54f, 1.00f}, DropTint::UP}}, // from its ice to the night
    {"GLACIER:SUNSET", {true, {1.00f, 0.71f, 0.21f}, {0.93f, 0.40f, 0.68f}, DropTint::UP}},
    {"ISLANDS:LAGOON", {true, {1.00f, 0.82f, 0.23f}}},                              // the sun
    {"KINTSUGI:NERO & GOLD", {true, {1.00f, 0.73f, 0.20f}}},                        // all gold
    {"KINTSUGI:OBSIDIAN & PLATINUM", {true, {0.95f, 0.95f, 0.97f}}},
    {"KINTSUGI:PORPHYRY & GOLD", {true, {1.00f, 0.78f, 0.30f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // its sparks' gold
    {"KINTSUGI:SERPENTINE & GOLD", {true, {1.00f, 0.85f, 0.44f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // its lightning's gold
    {"KINTSUGI:SLATE & SILVER", {true, {0.91f, 0.93f, 0.96f}}},
    {"KINTSUGI:SODALITE & GOLD", {true, {0.29f, 0.50f, 0.98f}}},
    {"LANTERNS:DUSK", {true, {1.00f, 0.75f, 0.29f}, {1.00f, 0.44f, 0.69f}, DropTint::RISING}}, // its lanterns' amber, its dusk's pink
    {"LANTERNS:MIDNIGHT", {true, {1.00f, 0.63f, 0.20f}}},                           // every lantern lit
    {"LANTERNS:MOONLESS", {true, {0.91f, 0.93f, 1.00f}}},
    {"LIGHTSOURCE:NEON", {true, {1.00f, 0.28f, 0.72f}, {0.18f, 0.80f, 0.96f}, DropTint::ACROSS}}, // its two lamps, each on its side
    {"LIGHTSOURCE:SILVER", {true, {0.94f, 0.95f, 0.98f}}},
    {"LIGHTSOURCE:TUNGSTEN", {true, {1.00f, 0.65f, 0.17f}}},
    {"LOST PANDA:LANTERN", {true, {0.58f, 0.84f, 0.18f}}},                          // bamboo
    {"MANGA:SHONEN", {true, {1.00f, 0.54f, 0.04f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // one spot color
    {"MEGACITY:DUNE", {true, {1.00f, 0.84f, 0.31f}}},
    {"MEGACITY:TWILIGHT", {true, {0.99f, 0.78f, 0.23f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // its lit windows
    {"NEON:AURORA", {true, {0.54f, 0.94f, 0.29f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::PLAIN, false, 3, {{0.25f, 0.88f, 0.77f}, {0.50f, 0.57f, 1.00f}, {0.82f, 0.49f, 1.00f}}}},
    {"NEON:EMBER", {true, {1.00f, 0.69f, 0.18f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::PLAIN, false, 3, {{1.00f, 0.43f, 0.24f}, {1.00f, 0.89f, 0.29f}, {1.00f, 0.35f, 0.64f}}}},
    {"NEON:NOCTURNE", {true, {0.12f, 0.85f, 0.78f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::PLAIN, false, 4, {{1.00f, 0.41f, 0.77f}, {1.00f, 0.88f, 0.23f}, {0.80f, 0.60f, 1.00f}, {1.00f, 0.58f, 0.25f}}}},
    {"NEON:ROSEWATER", {true, {0.96f, 0.94f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::PLAIN, false, 3, {{1.00f, 0.49f, 0.74f}, {1.00f, 0.80f, 0.31f}, {0.71f, 0.52f, 1.00f}}}},
    {"NEON:TIDE", {true, {0.18f, 0.88f, 0.82f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::PLAIN, false, 3, {{0.32f, 0.64f, 1.00f}, {0.61f, 0.94f, 0.37f}, {0.71f, 0.58f, 1.00f}}}},
    {"NOTEPAD:CHALK", {true, {0.96f, 0.96f, 0.94f}}},                               // white chalk
    {"NOTEPAD:FELT PENS", {true, {0.93f, 0.52f, 0.40f}}},                           // one felt pen, the paper through it
    {"ORIGAMI:INDIGO", {true, {0.96f, 0.95f, 0.92f}}},                              // white paper
    {"ORIGAMI:KAMI", {true, {1.00f, 0.36f, 0.61f}, {1.00f, 0.71f, 0.23f}, DropTint::UP, 0.75f}}, // one sheet, folded: from pink to gold
    {"PINK VIBE:BLUSH", {true, {0.99f, 0.95f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // ivory, a breath of gold
    {"PINK VIBE:CANDY", {true, {0.99f, 0.95f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}},
    {"PINK VIBE:ROSE", {true, {0.99f, 0.95f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}},
    {"PIXEL:CHERRY HILLS", {true, {1.00f, 0.65f, 0.80f}}},                          // sakura
    {"PIXEL:EMBER PEAKS", {true, {1.00f, 0.89f, 0.31f}}},                           // white hot
    {"PIXEL:JADE FALLS", {true, {0.18f, 0.86f, 0.55f}}},                            // jade
    {"PIXEL:NEON CITY", {true, {0.12f, 0.86f, 1.00f}}},
    {"PIXEL:PINE DUSK", {true, {1.00f, 0.82f, 0.24f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // gold
    {"PIXEL:RED CANYON", {true, {0.95f, 0.94f, 1.00f}}},                            // all white
    {"PIXEL:SEA CLIFFS", {true, {1.00f, 0.84f, 0.25f}}},
    {"PIXEL:SNOW PEAKS", {true, {0.96f, 0.98f, 1.00f}}},                            // snow
    {"PLANKS:HARDWOOD", {true, {0.94f, 0.71f, 0.36f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // varnished gold
    {"PLANKS:PINE", {true, {0.95f, 0.93f, 0.89f}}},                                 // white-washed
    {"POLAR NIGHT:ARCTIC TEAL", {true, {0.11f, 0.84f, 0.82f}, {0.49f, 0.58f, 1.00f}, DropTint::UP}},
    {"POLAR NIGHT:BLUE HOUR", {true, {0.35f, 0.66f, 1.00f}}},
    {"POLAR NIGHT:EMERALD", {true, {0.13f, 0.88f, 0.64f}, {0.72f, 0.53f, 1.00f}, DropTint::UP}}, // an aurora
    {"POLAR NIGHT:ICE FOG", {true, {0.91f, 0.97f, 0.96f}}},
    {"POLAR NIGHT:MOONLIT", {true, {0.92f, 0.95f, 1.00f}}},
    {"POLAR NIGHT:SOLAR STORM", {true, {1.00f, 0.84f, 0.16f}, {0.37f, 0.86f, 0.23f}, DropTint::UP}},
    {"POLAR NIGHT:VIOLET VEIL", {true, {0.71f, 0.47f, 1.00f}, {0.37f, 0.82f, 1.00f}, DropTint::UP}},
    {"PRISM:AURORA", {true, {0.18f, 0.88f, 0.54f}, {0.23f, 0.66f, 1.00f}, DropTint::ACROSS}},
    {"PRISM:CRYSTAL", {true, {0.07f, 0.74f, 0.96f}, {1.00f, 0.31f, 0.68f}, DropTint::ACROSS}}, // the light split
    {"PRISM:MOONLIGHT", {true, {0.56f, 0.82f, 1.00f}, {0.48f, 0.49f, 1.00f}, DropTint::ACROSS}},
    {"PRISM:ROSE QUARTZ", {true, {1.00f, 0.56f, 0.76f}, {0.71f, 0.52f, 1.00f}, DropTint::ACROSS}},
    {"PRISM:TUNGSTEN", {true, {1.00f, 0.82f, 0.23f}, {1.00f, 0.43f, 0.18f}, DropTint::ACROSS}},
    {"RAIN:FLOWER MARKET", {true, {0.56f, 0.64f, 1.00f}, {1.00f, 0.42f, 0.86f}, DropTint::ACROSS}}, // the blue sign and the pink one, each on its side
    {"RAIN:MONSOON", {true, {1.00f, 0.78f, 0.31f}, {1.00f, 0.54f, 0.54f}, DropTint::RISING}}, // its lanterns
    {"RAIN:NEON STREET", {true, {1.00f, 0.71f, 0.24f}, {1.00f, 0.38f, 0.74f}, DropTint::RISING}}, // the orange and the pink of its signs
    {"RAINY WINDOW:BLUE HOUR", {true, {0.35f, 0.61f, 1.00f}, {1.00f, 0.49f, 0.77f}, DropTint::RISING}}, // the evening's blue, a pink light
    {"RAINY WINDOW:HARBOR FOG", {true, {0.56f, 0.92f, 0.89f}}},
    {"RAINY WINDOW:NEON", {true, {1.00f, 0.67f, 0.24f}, {0.21f, 0.86f, 0.80f}, DropTint::RISING}}, // two of its signs
    {"RAINY WINDOW:SODIUM", {true, {1.00f, 0.42f, 0.74f}, {0.25f, 0.84f, 0.95f}, DropTint::RISING}}, // the pink and the cyan of its broken glass
    {"RISOGRAPH:FLUO PINK & BLUE", {true, {0.98f, 0.36f, 0.65f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // one ink
    {"RUINS:GREEK", {true, {0.95f, 0.94f, 0.91f}}},                                 // marble
    {"RUINS:MAYA", {true, {0.96f, 0.95f, 0.93f}}},                                  // white stone
    {"SHADOW:CINEMA", {true, {0.56f, 0.61f, 1.00f}, {1.00f, 0.47f, 0.72f}, DropTint::ACROSS, 0.00f}}, // two gels
    {"SKY WHALE:DUSK", {true, {0.28f, 0.88f, 0.63f}, {0.73f, 0.55f, 1.00f}, DropTint::UP}}, // its northern lights
    {"SKY WHALE:MOONLIGHT", {true, {0.91f, 0.95f, 1.00f}}},
    {"SONAR:TRENCH", {true, {0.18f, 0.77f, 0.71f}}},
    {"SUMI:AIZOME & OCHRE", {true, {0.86f, 0.57f, 0.12f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:KAKI & CHARCOAL", {true, {0.19f, 0.19f, 0.22f}, {0.94f, 0.52f, 0.18f}, DropTint::POSTER, 0.00f}}, // charcoal and kaki
    {"SUMI:MATCHA & RUST", {true, {0.41f, 0.66f, 0.20f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:MURASAKI & GOLD", {true, {0.60f, 0.35f, 0.82f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:SEPIA & CELADON", {true, {0.20f, 0.67f, 0.54f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SUMI:SUMI & SHU", {true, {0.35f, 0.49f, 0.86f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // an indigo ink, flooded
    {"SUMI:URUSHI & SILVER", {true, {0.90f, 0.92f, 0.96f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // silver
    {"SUMI:YORU & GOLD", {true, {1.00f, 0.73f, 0.24f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"SWISS POSTER:LAKE AT DUSK", {true, {0.42f, 0.27f, 0.59f}, {0.98f, 0.55f, 0.43f}, DropTint::POSTER, 0.00f}}, // its viaduct, its evening light
    {"TERRARIUM:MOSS", {true, {0.47f, 0.86f, 0.13f}}},                              // young shoots
    {"TIDE POOL:MORNING", {true, {0.89f, 0.91f, 0.94f}}},                           // silver
    {"TILES:BYZANTINE", {true, {0.96f, 0.75f, 0.21f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // its gold tesserae
    {"TILES:ROMAN", {true, {0.95f, 0.93f, 0.89f}}},                                 // marble
    {"TOPOGRAPHY:CYANOTYPE", {true, {0.95f, 0.97f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"TOPOGRAPHY:GRAPHITE", {true, {0.17f, 0.18f, 0.20f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // graphite
    {"TOPOGRAPHY:QUADRANGLE", {true, {0.35f, 0.61f, 0.94f}, vec3(-1.f), DropTint::SCALE, 0.00f, DropTint::Look::GOLD, false, 3, {{0.45f, 0.80f, 0.58f}, {0.86f, 0.86f, 0.38f}, {0.96f, 0.64f, 0.30f}}}}, // its own map
    {"TOPOGRAPHY:SWISS", {true, {0.29f, 0.65f, 0.88f}, vec3(-1.f), DropTint::SCALE, 0.00f, DropTint::Look::GOLD, false, 4, {{0.40f, 0.78f, 0.77f}, {0.42f, 0.75f, 0.49f}, {0.76f, 0.84f, 0.39f}, {0.96f, 0.82f, 0.29f}}}}, // its own map, from the water to the heights
    {"VANILLA:BLUSH", {true, {0.86f, 0.14f, 0.44f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:COBALT", {true, {1.00f, 0.88f, 0.12f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // a poster's yellow
    {"VANILLA:DAYLIGHT", {true, {0.43f, 0.24f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:EMBER", {true, {1.00f, 0.63f, 0.07f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:FERN", {true, {0.64f, 0.86f, 0.16f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:FROST", {true, {0.11f, 0.36f, 0.94f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:LAGOON", {true, {0.08f, 0.86f, 0.80f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:MIDNIGHT", {true, {0.98f, 0.29f, 0.78f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}},
    {"VANILLA:ONYX", {true, {1.00f, 0.88f, 0.12f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GOLD}}, // yellow on black
    {"VANILLA:PAPER", {true, {0.20f, 0.20f, 0.23f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // all ink
    {"VANILLA:PLUM", {true, {0.81f, 0.36f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:SAGE", {true, {0.06f, 0.60f, 0.36f}, vec3(-1.f), DropTint::TINT, 0.00f}},
    {"VANILLA:SLATE", {true, {0.95f, 0.74f, 0.23f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::GOLD}}, // gold
    {"VECTOR:MORPHO", {true, {0.18f, 0.58f, 1.00f}, {0.95f, 0.71f, 0.23f}, DropTint::POSTER, 0.75f, DropTint::Look::GLOW}}, // the blue and the gold of its rings
    {"WATERCOLOR:TURNER SUNSET", {true, {0.60f, 0.36f, 0.85f}, {0.97f, 0.57f, 0.18f}, DropTint::UP, 0.00f}}, // a sunset wash
    {"SWISS POSTER:ALPINE VILLAGE", {true, {0.12f, 0.49f, 0.35f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // the green of its firs
    {"GLOWING FOREST:FOXFIRE", {true, {1.00f, 0.35f, 0.71f}, {0.66f, 0.77f, 0.18f}, DropTint::POSTER, 0.00f, DropTint::Look::GLOW}}, // the two flat colors of its ground in the drop
    {"GLOWING FOREST:MOONSHADE", {true, {0.29f, 0.57f, 0.92f}, {0.96f, 0.90f, 0.31f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}},
    {"GLOWING FOREST:HONEYCAP", {true, {0.27f, 0.74f, 0.94f}, {0.83f, 0.72f, 0.23f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}},
    {"GLOWING FOREST:SPOREBLOOM", {true, {0.27f, 0.74f, 0.94f}, {0.90f, 0.24f, 0.55f}, DropTint::POSTER, 0.00f, DropTint::Look::GLOW}},
    {"GLOWING FOREST:VERDIGRIS", {true, {1.00f, 0.35f, 0.71f}, {0.19f, 0.69f, 0.28f}, DropTint::POSTER, 0.00f, DropTint::Look::GLOW}},
    {"MYCELIUM:GLACIER", {true, {1.00f, 0.60f, 0.29f}, {0.96f, 0.41f, 0.85f}, DropTint::RISING}}, // the warm colors of its mushrooms' pulse
    {"MYCELIUM:ORCHID", {true, {1.00f, 0.65f, 0.24f}, {1.00f, 0.42f, 0.43f}, DropTint::RISING}},
    {"MYCELIUM:EMBER", {true, {1.00f, 0.37f, 0.59f}, {0.83f, 0.49f, 1.00f}, DropTint::RISING}},
    {"MYCELIUM:JADE", {true, {1.00f, 0.66f, 0.27f}, {1.00f, 0.37f, 0.55f}, DropTint::RISING}},
    {"ORBITAL STATION", {true, {1.00f, 1.00f, 1.00f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::SHINE}}, // its modules lit, in their own colors
    {"BRUTALIST:DUSK", {true, {1.00f, 0.69f, 0.29f}}},                              // its lit windows
    {"BRUTALIST:MOONLIGHT", {true, {1.00f, 0.82f, 0.48f}}},                         // its lit windows
    {"FRACTAL:OBSIDIAN", {true, {1.00f, 0.94f, 0.81f}}},                            // a warm white
    {"FRACTAL:RAINBOW", {true, {1.00f, 0.71f, 0.36f}, {0.80f, 0.49f, 1.00f}, DropTint::RISING}}, // its warm lines, its violet
    {"FRACTAL:MIDNIGHT", {true, {0.50f, 0.55f, 1.00f}, {0.91f, 0.52f, 0.94f}, DropTint::RISING}},
    {"ISLANDS:MOONLIGHT", {true, {1.00f, 0.94f, 0.81f}}},                           // the moon
    {"MANGA:AI", {true, {1.00f, 0.54f, 0.04f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // as SHONEN
    {"MANGA:NEWSPRINT", {true, {1.00f, 0.54f, 0.04f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // as SHONEN
    {"SWISS POSTER:GRAND SOM", {true, {0.12f, 0.48f, 0.34f}, {0.91f, 0.60f, 0.07f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}}, // its firs, its sun
    {"SWISS POSTER:AUTUMN VALLEY", {true, {0.16f, 0.42f, 0.33f}, {0.90f, 0.49f, 0.13f}, DropTint::POSTER, 0.00f}}, // its firs, its larches
    {"SWISS POSTER:WINTER MORNING", {true, {0.17f, 0.38f, 0.64f}, {0.93f, 0.63f, 0.19f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}}, // its train, its windows
    {"CELESTIAL OCEAN:ICE MOON", {true, {0.08f, 0.84f, 0.77f}, {0.94f, 0.98f, 1.00f}, DropTint::RISING}}, // turquoise and white
    {"CELESTIAL OCEAN:MIDNIGHT", {true, {0.35f, 0.51f, 1.00f}, {0.94f, 0.96f, 1.00f}, DropTint::RISING}}, // blue and white
    {"MEGACITY:AURORA", {true, {0.66f, 0.45f, 1.00f}, {1.00f, 0.56f, 0.43f}, DropTint::RISING}}, // its violet, its warm lights
    {"ARCHITECT:TROPICS", {true, {1.00f, 0.70f, 0.11f}, {0.82f, 0.81f, 0.78f}, DropTint::POSTER, 0.72f, DropTint::Look::GOLD}}, // its cranes' hooks, light concrete
    {"ARCHITECT:PINEWOOD", {true, {0.92f, 0.38f, 0.22f}, {0.82f, 0.81f, 0.78f}, DropTint::POSTER}}, // its cranes, light concrete
    {"MEGACITY:NEON", {true, {1.00f, 0.36f, 0.75f}, {0.13f, 0.83f, 0.70f}, DropTint::POSTER, 0.60f}}, // its pink, its green
    {"VECTOR:LUNA", {true, {1.00f, 0.42f, 0.56f}, {0.31f, 0.88f, 0.48f}, DropTint::POSTER, 0.75f, DropTint::Look::GLOW}}, // the green and the pink of its rings
    {"CRYSTAL CAVE:AMETHYST", {true, {1.00f, 0.49f, 0.82f}}},                       // the pink of its crystals
    {"RISOGRAPH:TEAL & YELLOW", {true, {0.08f, 0.60f, 0.59f}, {0.96f, 0.78f, 0.12f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}}, // its two inks
    {"WATERCOLOR:PROVENCE LAVENDER", {true, {0.45f, 0.71f, 0.36f}, {0.75f, 0.64f, 0.96f}, DropTint::POSTER, 0.00f}}, // its fields' green, its lavender
    {"VECTOR:PEACOCK", {true, {0.19f, 0.80f, 0.50f}, {0.95f, 0.36f, 0.93f}, DropTint::POSTER, 0.75f, DropTint::Look::GLOW}}, // its magenta, its green
    {"CRYSTAL CAVE:ICE", {true, {1.00f, 0.82f, 0.29f}, vec3(-1.f), DropTint::TINT, 0.72f, DropTint::Look::GOLD}}, // the yellow of its crystals
    {"ISLANDS:PINK HOUR", {true, {0.96f, 0.80f, 0.41f}, {1.00f, 0.54f, 0.53f}, DropTint::RISING}}, // the yellow of its sand, a coral pink
    {"MANGA:AKA", {true, {0.94f, 0.41f, 0.31f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // the red of its page
    {"RISOGRAPH:YELLOW & PURPLE", {true, {1.00f, 0.36f, 0.69f}, vec3(-1.f), DropTint::TINT, 0.00f}}, // its pink
    {"LOST PANDA:BLOSSOM", {true, {1.00f, 0.64f, 0.74f}}},
    {"MANGA:YORU", {true, {1.00f, 0.44f, 0.50f}, vec3(-1.f), DropTint::TINT, 0.00f, DropTint::Look::SOFT}}, // its dragon's crest
    {"GLACIER:DEEP", {true, {0.71f, 0.56f, 1.00f}, {0.47f, 0.72f, 1.00f}, DropTint::ACROSS}}, // its violet, its blue, light
    {"TIDE POOL:FEVER", {true, {0.89f, 0.91f, 0.94f}}},                             // white, as the others
    {"TIDE POOL:NORTH SEA", {true, {0.89f, 0.91f, 0.94f}}},
    {"TIDE POOL:MIDNIGHT", {true, {0.89f, 0.91f, 0.94f}}},
    {"LOST PANDA:SUNNY", {true, {0.58f, 0.84f, 0.18f}}},                            // as LANTERN
    {"SHADOW:BLUEPRINT", {true, {1.00f, 0.71f, 0.24f}, {1.00f, 0.43f, 0.36f}, DropTint::ACROSS, 0.00f}}, // two warm lights
    {"GLACIER:ICE", {true, {0.36f, 0.89f, 0.86f}, {0.53f, 0.73f, 1.00f}, DropTint::ACROSS}}, // its two ices
    {"BRUTALIST:WINTER", {true, {1.00f, 0.65f, 0.53f}}},                            // its crane, warm in the grey, pale
    {"TILES:TRENCADIS", {true, {1.00f, 0.49f, 0.39f}, vec3(-1.f), DropTint::POSTER, 0.72f, DropTint::Look::PLAIN, false, 2, {{0.40f, 0.71f, 1.00f}, {1.00f, 0.86f, 0.42f}}}}, // its red, its blue, its yellow
    {"CORAL REEF:OUTER REEF", {true, {0.96f, 0.80f, 0.41f}, {1.00f, 0.50f, 0.60f}, DropTint::RISING}}, // the yellow of its sand, a coral pink
    {"TERRARIUM:DESERT", {true, {1.00f, 0.55f, 0.73f}, {0.64f, 0.94f, 0.80f}, DropTint::POSTER}}, // its cactuses' flowers, their green, light
    {"TERRARIUM:ORCHID", {true, {1.00f, 0.50f, 0.80f}, {0.62f, 0.88f, 0.37f}, DropTint::POSTER}}, // its orchids, its leaves
    {"WATERCOLOR:STORM GREY", {true, {0.94f, 0.64f, 0.20f}, {0.49f, 0.71f, 0.94f}, DropTint::POSTER, 0.00f, DropTint::Look::GOLD}}, // gold and the blue of its sky
