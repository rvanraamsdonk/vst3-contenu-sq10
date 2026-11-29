#pragma once

#include <juce_graphics/juce_graphics.h>
#include "Tokens.h"

/** The live palette, from the tokens in Tokens.h. Light or dark, switched at runtime with applyTheme()
    (the product saves the choice per computer and repaints). All instances in a process share it. */
namespace contenu::colours
{
#define CONTENU_THEMED_COLOUR(id, css, l, d, role) inline juce::Colour id { l };
#define CONTENU_FIXED_COLOUR(id, css, v, role) inline const juce::Colour id { v };
CONTENU_THEMED_TOKENS (CONTENU_THEMED_COLOUR)
CONTENU_FIXED_TOKENS (CONTENU_FIXED_COLOUR)
#undef CONTENU_THEMED_COLOUR
#undef CONTENU_FIXED_COLOUR

namespace dots
{
#define CONTENU_DOT_COLOUR(id, css, v, role) inline const juce::Colour id { v };
CONTENU_PRODUCT_DOTS (CONTENU_DOT_COLOUR)
#undef CONTENU_DOT_COLOUR
}

inline bool dark = false;

inline void applyTheme (bool useDark)
{
    dark = useDark;
#define CONTENU_APPLY_COLOUR(id, css, l, d, role) id = juce::Colour (useDark ? (juce::uint32) d : (juce::uint32) l);
    CONTENU_THEMED_TOKENS (CONTENU_APPLY_COLOUR)
#undef CONTENU_APPLY_COLOUR
}
} // namespace contenu::colours
