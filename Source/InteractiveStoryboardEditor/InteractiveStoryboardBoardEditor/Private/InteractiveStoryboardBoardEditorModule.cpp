// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorModule.h"

#include "InteractiveStoryboardBoardEditorToolkit.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/** Implementation of the module of the board editor. */
class FInteractiveStoryboardBoardEditorModule
    : public IInteractiveStoryboardBoardEditorModule
{
public:
    //~ Begin IInteractiveStoryboardBoardEditorModule
    virtual bool OpenBoardEditor( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& ToolkitHost, UInteractiveStoryboardBoard* RootBoard ) override;
    virtual FName GetBoardEditorName() const override;
    //~ End IInteractiveStoryboardBoardEditorModule
};

bool
FInteractiveStoryboardBoardEditorModule::OpenBoardEditor( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& ToolkitHost, UInteractiveStoryboardBoard* RootBoard ) //override
{
    if( !RootBoard )
        return false;

    // The toolkit is kept alive by the toolkit manager, until its editor is closed
    TSharedRef<FInteractiveStoryboardBoardEditorToolkit> Toolkit = MakeShared<FInteractiveStoryboardBoardEditorToolkit>();
    Toolkit->Initialize( Mode, ToolkitHost, RootBoard );

    return true;
}

FName
FInteractiveStoryboardBoardEditorModule::GetBoardEditorName() const //override
{
    return FInteractiveStoryboardBoardEditorToolkit::ToolkitName;
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

IMPLEMENT_MODULE( Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorModule, InteractiveStoryboardBoardEditor )
