#include "wp/game.h"

#include <iterator>

namespace wp::game {

namespace {

// Rhythm Heaven Fever no usa módulos REL "sideways" como Wii Party. Lista vacía.
constexpr const char* kSidewaysModules[] = {""};

// "boot" (notice_module) e "inst"/"mg" son nombres de Wii Party. RHF no tiene módulos REL, así que
// module_loaded() nunca los encuentra: el salto automático del aviso (system.skip_notices) queda
// inactivo y el aviso de la Wii Remote se pasa solo con una pulsación real (ver docs/PROGRESS.md, 35).
constexpr Description kDescription = {
    "Rhythm Heaven Fever",
    "rhythmheaven",
    "games/rhf/extracted",
    "games/rhf/nand",
    "games/rhf/settings.ini",
    "games/rhf/textures",
    "boot",
    kSidewaysModules,
    0,
    "inst",
    "mg",
};

}

const Description& description() {
    return kDescription;
}

}
