/* Walking clockwise from the left flipper, the outer band continues into
   the launch alley. Open ends at the bottom leave the center drain free. */
{RETURN_LEFT, 52,202, 24,188},
{STEEL, 24,188, 13,179},
{STEEL, 13,179, 7,165},
{STEEL, 7,165, 7,54},
{STEEL, 7,54, 12,35},
{STEEL, 12,35, 25,19},
{STEEL, 25,19, 42,10},
{STEEL, 42,10, 61,6},
{STEEL, 61,6, 141,6},
{STEEL, 141,6, 159,9},
{STEEL, 159,9, 174,17},
{STEEL, 174,17, 185,28},
{STEEL, 185,28, 192,43},
{STEEL, 192,43, 194,59},
{STEEL, 194,59, 194,223},
{STEEL, 178,223, 178,58},
{STEEL, 178,58, 174,45},
{STEEL, 174,45, 168,37},
{STEEL, 178,165, 171,179},
{STEEL, 171,179, 159,188},
{RETURN_RIGHT, 159,188, 132,202},

/* Slings have one live diagonal rubber and two passive return-lane wires. */
{SLING, 20,147, 48,186},
{WIRE, 48,186, 23,172},
{WIRE, 23,172, 20,147},
{SLING, 164,147, 136,186},
{WIRE, 136,186, 161,172},
{WIRE, 161,172, 164,147},

/* Each vent is a stand-up target protruding from the side of the field. */
{PORT, 11,120, 20,106},
{WIRE, 20,106, 9,100},
{STARBOARD, 174,120, 164,106},
{WIRE, 164,106, 176,100},

/* Short rounded dividers separate the three skill-shot rollovers. */
{WIRE, 69,24, 68,33},
{WIRE, 111,24, 112,33},
