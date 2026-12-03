// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "ArianeEditorProjectSettings.h"

UArianeEditorProjectSettings::UArianeEditorProjectSettings( const FObjectInitializer& iObjectInitializer )
    : Super( iObjectInitializer )
{
}

//Static
UArianeEditorProjectSettings*
UArianeEditorProjectSettings::Get()
{
    return GetMutableDefault<UArianeEditorProjectSettings>();
}
