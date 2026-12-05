#include "schemes/lexers/Lexers.h"

#include <ILexer.h>
#include <Lexilla.h>

#include <cstring>

namespace PnLexers {

const char *const *names()
{
    static const char *const list[] = {"velocity", "log", nullptr};
    return list;
}

Scintilla::ILexer5 *create(const char *name)
{
    if (std::strcmp(name, "velocity") == 0)
        return createVelocity();
    if (std::strcmp(name, "log") == 0)
        return createLog();
    return CreateLexer(name);
}

} // namespace PnLexers
