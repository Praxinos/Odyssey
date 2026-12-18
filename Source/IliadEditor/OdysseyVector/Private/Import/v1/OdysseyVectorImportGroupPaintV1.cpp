// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Import/v1/OdysseyVectorImport.h"
// from module OdysseyFile
#include "OdysseyFile.h"
#include "OdysseyVectorBucket.h"
#include "OdysseyVectorGroupPaint.h"

void
FOdysseyVectorImportV1::ReadBucketEntry( FOdysseyVectorBucket& iBucket, uint64 iChunkEnd, FArchive &Ar )
{
    FOdysseyFile::ReadChunks( iChunkEnd
                            , Ar
                            , [&iBucket](uint32 iChunkID, uint64 iChunkLen, FArchive &Ar) -> void
        {
            switch( iChunkID )
            {
                case FOdysseyFile::VectorV1::CHUNK_BUCKET_PROPAGATED:
                {
                    uint32 propagated;

                    Ar << propagated;

                    iBucket.SetPropagated( propagated ? true : false );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_ROTATION:
                {
                    double rotation;

                    Ar << rotation;

                    iBucket.SetRotation( rotation );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_POSITION:
                {
                    double x;
                    double y;

                    Ar << x;
                    Ar << y;

                    iBucket.SetPosition( x, y );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_SOLIDCOLOR:
                {
                    uint8 R, G, B, A;

                    Ar << R;
                    Ar << G;
                    Ar << B;
                    Ar << A;

                    iBucket.SetColorMode( eBucketColorMode::SolidColor );
                    iBucket.SetSolidColor( R, G, B, A );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_GRADIENT: // container
                   iBucket.SetColorMode( eBucketColorMode::LinearGradient );
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_GRADIENT_STOP:
                {
                    uint8 R,G,B,A;
                    double stopAt;

                    Ar << R;
                    Ar << G;
                    Ar << B;
                    Ar << A;

                    Ar << stopAt;

                    if( stopAt == 0.0f ) iBucket.SetGradientColor0( R, G, B, A );
                    if( stopAt == 1.0f ) iBucket.SetGradientColor1( R, G, B, A );
                }
                break;

                default:
                // Mandatory
                    Ar.Seek( Ar.Tell() + iChunkLen );
                break;
            }
        } );
}

void
FOdysseyVectorImportV1::ReadGroupPaint( FOdysseyVectorGroupPaint& iPaintGroup, uint64 iChunkEnd, FArchive &Ar )
{
    FOdysseyFile::ReadChunks( iChunkEnd
                            , Ar
                            , [&iPaintGroup](uint32 iChunkID, uint64 iChunkLen, FArchive &Ar) -> void
        {
            switch( iChunkID )
            {
                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_BUCKETS:
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_WIREFRAME:
                {
                    uint32 wireframe;

                    Ar << wireframe;

                    iPaintGroup.SetWireframe( wireframe ? true : false );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_WIREFRAMECOLOR:
                {
                    uint8 R, G, B, A;

                    Ar << R;
                    Ar << G;
                    Ar << B;
                    Ar << A;

                    iPaintGroup.SetWireframeColor( R, G, B, A );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_MONOCHROME:
                {
                    uint32 monochrome;

                    Ar << monochrome;

                    iPaintGroup.SetMonochrome( monochrome ? true : false );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_MONOCHROMECOLOR:
                {
                    uint8 R, G, B, A;

                    Ar << R;
                    Ar << G;
                    Ar << B;
                    Ar << A;

                    iPaintGroup.SetMonochromeColor( R, G, B, A );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_PAINTED:
                {
                    uint32 painted;

                    Ar << painted;

                    iPaintGroup.SetPainted( painted ? true : false );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_GAP:
                break;

                case FOdysseyFile::VectorV1::CHUNK_GROUPPAINT_GAP_TOLERANCE:
                {
                    double gapTolerance;

                    Ar << gapTolerance;

                    iPaintGroup.SetGapTolerance( gapTolerance );
                }
                break;

                case FOdysseyFile::VectorV1::CHUNK_BUCKET_ENTRY:
                {
                    FOdysseyVectorBucket* bucket = new FOdysseyVectorBucket( &iPaintGroup, 0.0f, 0.0f, false );

                    iPaintGroup.AddBucket( bucket );

                    ReadBucket( *bucket, Ar.Tell() + iChunkLen, Ar );
                }
                break;

                default:
                // Mandatory
                    Ar.Seek( Ar.Tell() + iChunkLen );
                break;
            }
        } );
}
