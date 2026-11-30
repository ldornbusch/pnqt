#include "editor/EditorView.h"

#include "editor/Minimap.h"

EditorView::~EditorView()
{
    delete m_minimap;   // its destructor resets our right margin
}
