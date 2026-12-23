#ifndef SPIN_LAVA_SIM_H
#define SPIN_LAVA_SIM_H

class LavaSim {
public:
    static bool advance(double now, float level, float kick);

    static unsigned int texture();
};

#endif
