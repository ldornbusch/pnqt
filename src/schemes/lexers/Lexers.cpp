#include "schemes/lexers/Lexers.h"

#include <ILexer.h>
#include <Lexilla.h>

#include <cstring>

namespace PnLexers {

const char *const *names()
{
    static const char *const list[] = {"velocity", nullptr};
    return list;
}

Scintilla::ILexer5 *create(const char *name)
{
    if (std::strcmp(name, "velocity") == 0)
        return createVelocity();
    return CreateLexer(name);
}

} // namespace PnLexers
