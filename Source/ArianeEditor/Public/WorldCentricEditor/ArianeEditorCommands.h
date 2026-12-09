// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal headers
#include "Framework/Commands/Commands.h"

class FArianeEditorCommands : public TCommands<FArianeEditorCommands>
{
public:
    FArianeEditorCommands();

    virtual void RegisterCommands() override;

    static void BindCommands();

    TSharedPtr<FUICommandList> Commands;

    TSharedPtr<FUICommandInfo> LaunchAriane;

    // Tools
    TSharedPtr<FUICommandInfo> ActivatePathDrawingTool;
    TSharedPtr<FUICommandInfo> ActivatePathEditTool;
    TSharedPtr<FUICommandInfo> ActivateEraserTool;
    TSharedPtr<FUICommandInfo> ActivatePaintBucketTool;
    TSharedPtr<FUICommandInfo> SetToolRadius;
};
