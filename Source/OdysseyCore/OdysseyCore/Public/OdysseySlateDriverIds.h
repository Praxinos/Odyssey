// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

#include <type_traits>

/**
 * Ids of the widgets a class creates, for the tests driving the
 * interface.
 *
 * A test finds a widget by its id, set on the widget as a metadata
 * (see FDriverMetaData::Id()). The ids are declared by the class
 * which creates the widgets, in a struct FSlateDriverId nested in the
 * class, like its Slate arguments:
 *
 *     class SMyList : public SCompoundWidget
 *     {
 *     public:
 *         SLATEDRIVER_IDS_BEGIN( SMyList )
 *             // The button adding an item
 *             SLATEDRIVER_ID( AddButton )
 *             // The row of an item, the key being the item
 *             SLATEDRIVER_ID_WITH_KEY( Row )
 *         SLATEDRIVER_IDS_END()
 *     };
 *
 * - SMyList::FSlateDriverId::AddButton is the name
 *   "<module>.SMyList.AddButton"
 * - SMyList::FSlateDriverId::Row( "Panel", PanelId ) is the name
 *   "<module>.SMyList.Row.Panel:<PanelId>"
 *
 * So an id tells where its widget is created: the module is the
 * module being compiled (UE_MODULE_NAME), and the class is checked by
 * the compiler, which refuses a class which is not the class
 * declaring the ids: a renamed class, or ids copied from another
 * class.
 *
 * Each id is documented like a Slate argument, by a comment above
 * it.
 *
 * The widget gets its id where it is created:
 *
 *     SNew( SButton )
 *     .AddMetaData( FDriverMetaData::Id( FSlateDriverId::AddButton ) )
 *
 * The macros end their own statements: no ';' after them.
 *
 * @note The module of an id is the module compiling the header of
 *       the class: a class declared in a public header included by
 *       another module would get another id there. The macros are
 *       for the classes declared in the private headers of a module.
 */

namespace Odyssey
{
namespace SlateDriver
{

/**
 * Return the id of a widget. Used by SLATEDRIVER_ID().
 *
 * @param Prefix    Module and class creating the widget, as "<module>.<class>.".
 * @param Role      Role of the widget in its class.
 */
inline FName
MakeId( const TCHAR* Prefix, const TCHAR* Role )
{
    return FName( *( FString( Prefix ) + Role ) );
}

/**
 * Return the id of a widget created several times by its class,
 * once for each key. Used by SLATEDRIVER_ID_WITH_KEY().
 *
 * @param Prefix    Module and class creating the widget, as "<module>.<class>.".
 * @param Role      Role of the widget in its class.
 * @param Kind      Kind of the key, its first part.
 * @param Value     Value of the key, its second part.
 */
inline FName
MakeIdWithKey( const TCHAR* Prefix, const TCHAR* Role, FName Kind, const FString& Value )
{
    // A name has a maximal length
    return FName( *FString::Printf( TEXT( "%s%s.%s:%s" ), Prefix, Role, *Kind.ToString(), *Value ).Left( NAME_SIZE - 1 ) );
}

} // namespace SlateDriver
} // namespace Odyssey

/** Start the ids of the widgets created by a class (see the top of the file): declare its nested struct FSlateDriverId. */
#define SLATEDRIVER_IDS_BEGIN( OwnerClass ) \
    struct FSlateDriverId \
    { \
        static_assert( std::is_same_v<OwnerClass::FSlateDriverId, FSlateDriverId>, "SLATEDRIVER_IDS_BEGIN() must be given the class declaring the ids: " #OwnerClass " is another class" ); \
        static const TCHAR* GetPrefix() { return TEXT( UE_MODULE_NAME ) TEXT( "." ) TEXT( #OwnerClass ) TEXT( "." ); }

/** Declare the id of a widget created once by the class: the name FSlateDriverId::Role, "<module>.<class>.<Role>". */
#define SLATEDRIVER_ID( Role ) \
        inline static const FName Role { ::Odyssey::SlateDriver::MakeId( GetPrefix(), TEXT( #Role ) ) };

/**
 * Declare the id of a widget created by the class once for each
 * key: the functions FSlateDriverId::Role( Kind, Value ), returning
 * "<module>.<class>.<Role>.<Kind>:<Value>". The value of the key is a
 * name, or a guid written as its 32 digits.
 */
#define SLATEDRIVER_ID_WITH_KEY( Role ) \
        static FName Role( FName Kind, FName Value ) { return ::Odyssey::SlateDriver::MakeIdWithKey( GetPrefix(), TEXT( #Role ), Kind, Value.ToString() ); } \
        static FName Role( FName Kind, const FGuid& Value ) { return ::Odyssey::SlateDriver::MakeIdWithKey( GetPrefix(), TEXT( #Role ), Kind, Value.ToString( EGuidFormats::Digits ) ); }

/** End the ids of the widgets created by a class. */
#define SLATEDRIVER_IDS_END() \
    };
