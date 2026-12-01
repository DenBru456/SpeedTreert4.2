///////////////////////////////////////////////////////////////////////  
//
//  *** INTERACTIVE DATA VISUALIZATION (IDV) CONFIDENTIAL AND PROPRIETARY INFORMATION ***
//
//  This software is supplied under the terms of a license agreement or
//  nondisclosure agreement with Interactive Data Visualization, Inc. and
//  may not be copied, disclosed, or exploited except in accordance with 
//  the terms of that agreement.
//
//      Copyright (c) 2003-2008 IDV, Inc.
//      All rights reserved in all media.
//
//      IDV, Inc.
//      Web: http://www.idvinc.com


///////////////////////////////////////////////////////////////////////  
//  Preprocessor

#include "Environment.h"

#ifdef SPEEDTREE_EXTRAS

#include "stl_vector.h"
#include "IdvGlobal.h"
#include "IdvState.h"
#include "IdvFilename.h"
#include "UpVector.h"
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Constants

const int c_nGroundRes = 10;
#ifdef PS3
const char* c_pEnvironmentShaderFilename = "SpeedTreeShaders.cgelf";
#else
const char* c_pEnvironmentShaderFilename = "Environment.fx";
#endif


///////////////////////////////////////////////////////////////////////  
//  SVertex

struct SVertex
{
        void    Set(float x, float y, float z)
        {
            m_afCoords[0] = x;
            m_afCoords[1] = y;
            m_afCoords[2] = z;
            m_afCoords[3] = 1.0f;
            m_afTexCoords[0] = x * m_fGroundRepeat;
#ifdef SPEEDTREE_UPVECTOR_Y
            m_afTexCoords[1] = z * m_fGroundRepeat;
#else
            m_afTexCoords[1] = y * m_fGroundRepeat;
#endif
        }

        float   m_afCoords[4];
        float   m_afTexCoords[2];

static  float   m_fGroundRepeat;
};

float SVertex::m_fGroundRepeat = 0.025f;


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::CEnvironment

CEnvironment::CEnvironment( ) :
    m_nNumVerts(0),
    m_fFogStart(-1.0f),
    m_fFogEnd(-1.0f)
{
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::~CEnvironment

CEnvironment::~CEnvironment( )
{
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::IsInitialized

bool CEnvironment::IsInitialized(void) const
{
    return m_cGroundGeometry.NumVertices( ) > 0;
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::Init

bool CEnvironment::Init(const st_string& strShaderPath,
                        float fFogStart, 
                        float fFogEnd,
                        const float afFogColor[3],
                        float fGroundRepeat)
{
    bool bSuccess = false;

    // fog
    m_fFogStart = fFogStart;
    m_fFogEnd = fFogEnd;
    m_cFogColor.Set(afFogColor[0], afFogColor[1], afFogColor[2]);

    // ground texture repeat
    SVertex::m_fGroundRepeat = fGroundRepeat;

    // load ground texture
    const st_string strGroundTexture = "Ground.dds";
    st_string strGroundFilename = CSpeedTreeResource::FindFile(strGroundTexture);
    if (!strGroundFilename.empty( ))
    {
        bSuccess = m_texGround.Load(strGroundFilename);
        if (!bSuccess)
            IdvWarning("Failed to load ground texture [%s]\n", strGroundFilename.c_str( ));
    }
    else
        IdvWarning("Failed to find ground texture [%s]\n", strGroundTexture.c_str( ));

    // init ground geometry
    InitGround( );

    // load wind icon texture
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
    const st_string strLocalWindTexture = "LocalWindEffect.dds";
    st_string strLocalWindFilename = CSpeedTreeResource::FindFile(strLocalWindTexture);
    if (!strLocalWindFilename.empty( ))
    {
        bSuccess = m_texWindIcon.Load(strLocalWindFilename);
        if (!bSuccess)
            IdvWarning("Failed to load local wind texture [%s]\n", strLocalWindFilename.c_str( ));
    }
    else
        IdvWarning("Failed to find local wind effect texture [%s]\n", strLocalWindTexture.c_str( ));

    // init wind icon texture
    InitWindIcons( );
#endif

    // load shader
    bSuccess = LoadShaders(strShaderPath + c_pEnvironmentShaderFilename);

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::DrawGround
//
//  The ground can't be drawn as a single quad due to per-vertex fog computations.

void CEnvironment::DrawGround(const float afExtents[6])
{
    // setup the render state
    CIdvState::SetBlending(true);
    CIdvState::SetAlphaTesting(false);

    // update shader constants
    (void) m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix( );
    (void) m_conGroundTexture.SetTexture(m_texGround);
    (void) m_conGroundColor.Set4f(1.0f, 1.0f, 1.0f, 1.0f);
    (void) m_conFogColor.Set3fv(m_cFogColor);
    (void) m_conFogParams.Set3f(m_fFogStart, m_fFogEnd, m_fFogEnd - m_fFogStart);

    // copy and grow the extents
    float fWidth = afExtents[3] - afExtents[0];
#ifdef SPEEDTREE_UPVECTOR_Y
    float fLength = afExtents[5] - afExtents[2];
#else
    float fLength = afExtents[4] - afExtents[1];
#endif
    
    float afAdjustedExtents[6] = 
    { 
#ifdef SPEEDTREE_UPVECTOR_Y
        afExtents[0] - 0.25f * fWidth, afExtents[1], afExtents[2] - 0.25f * fLength,
        afExtents[3] + 0.25f * fWidth, afExtents[4], afExtents[5] + 0.25f * fLength 
#else
        afExtents[0] - 0.25f * fWidth, afExtents[1] - 0.25f * fLength, afExtents[2],
        afExtents[3] + 0.25f * fWidth, afExtents[4] + 0.25f * fLength, afExtents[5] 
#endif
    };

    // update geometry buffers
    static SVertex asGrid[c_nGroundRes * c_nGroundRes];
    float fDeltaX = (afAdjustedExtents[3] - afAdjustedExtents[0]) / float(c_nGroundRes - 1);
#ifdef SPEEDTREE_UPVECTOR_Y
    float fDeltaZ = (afAdjustedExtents[5] - afAdjustedExtents[2]) / float(c_nGroundRes - 1);
#else
    float fDeltaY = (afAdjustedExtents[4] - afAdjustedExtents[1]) / float(c_nGroundRes - 1);
#endif

    SVertex* pVertex = asGrid;
#ifdef SPEEDTREE_UPVECTOR_Y
    float z = afAdjustedExtents[2];
#else
    float y = afAdjustedExtents[1];
#endif
    for (int i = 0; i < c_nGroundRes; ++i)
    {
        float x = afAdjustedExtents[0];
        for (int j = 0; j < c_nGroundRes; ++j)
        {
#ifdef SPEEDTREE_UPVECTOR_Y
            pVertex->Set(x, 0.0f, z);
#else
            pVertex->Set(x, y, 0.0f);
#endif
            x += fDeltaX;
            ++pVertex;
        }
#ifdef SPEEDTREE_UPVECTOR_Y
        z += fDeltaZ;
#else
        y += fDeltaY;
#endif
    }
    st_assert(pVertex - asGrid == c_nGroundRes * c_nGroundRes);
    m_cGroundGeometry.SetBuffer((void*) asGrid, c_nGroundRes * c_nGroundRes);

    m_cGroundTechnique.Begin( );
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cGroundTechnique.CommitChanges( );
#endif

    if (m_cGroundGeometry.BindVertexBuffer(true))
    {
        if (m_cGroundGeometry.BindIndexBuffer( ))
        {
            (void) m_cGroundGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLE_STRIP, 0, m_nNumVerts);
            (void) m_cGroundGeometry.UnBindIndexBuffer( );
        }
        (void) m_cGroundGeometry.UnBindVertexBuffer(true);
    }
    m_cGroundTechnique.End( );

    // restore the render state
    CIdvState::SetBlending(false);
    CIdvState::SetAlphaTesting(true);
}


#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)

///////////////////////////////////////////////////////////////////////  
//  CEnvironment::DrawWindIcons

void CEnvironment::DrawWindIcons(float fTime, const st_vector_windsource& vSources, const float afModelviewMatrix[16])
{
    CIdvState::SetFaceCulling(CIdvState::NONE);
    CIdvState::SetAlphaTesting(false);
    CIdvState::SetDepthMask(false);

    m_cWindIconTechnique.Begin( );

    (void) m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix( );

    (void) m_conWindIconTexture.SetTexture(m_texWindIcon);

    int nNumSources = int(vSources.size( ));
    for (int i = 0; i < nNumSources; ++i)
    {
        const CLocalWindSource* pSource = vSources[i];
        if (!pSource->ConfigIsLoaded( ))
            continue;

        const idv::Vec3& vPos = pSource->Position( );

        // make a few queries
        const float c_fIconSize = pSource->IconSize( );
        const float* c_pIconColor = pSource->IconColor( );
        const float c_fOpacity = (pSource->BlendValue( ) == c_fWindBlendOff ? 1.0f : 1.0f - pSource->BlendValue( )) * pSource->IconColor( )[3];

        // shadow
        CIdvState::SetBlending(true);
        float fShadowHeight = c_fIconSize * 10.0f;
#ifdef SPEEDTREE_UPVECTOR_Y
        (void) m_conWindIconPos.Set3f(vPos[0], 0.1f, vPos[2]);
        (void) m_conWindIconScale.Set1f(c_fIconSize * (1.0f + 1.5f * vPos[1] / fShadowHeight));
        (void) m_conWindIconColor.Set4f(0.0f, 0.0f, 0.0f, c_fOpacity * 0.1f + (c_fOpacity * (1.0f - (min(vPos[1] / fShadowHeight, 1.0f)))));
#else
        (void) m_conWindIconPos.Set3f(vPos[0], vPos[1], 0.1f);
        (void) m_conWindIconScale.Set1f(c_fIconSize * (1.0f + 1.5f * vPos[2] / fShadowHeight));
        (void) m_conWindIconColor.Set4f(0.0f, 0.0f, 0.0f, c_fOpacity * 0.1f + (c_fOpacity * (1.0f - (min(vPos[2] / fShadowHeight, 1.0f)))));
#endif

        idv::Transform matShadowRotate;
#ifdef SPEEDTREE_UPVECTOR_Y
        matShadowRotate.Rotate(90.0f, 'x');
        matShadowRotate.Rotate(fTime * 300.0f, 'y');
#else
        matShadowRotate.Rotate(fTime * 300.0f, 'z');
#endif
        (void) m_conWindIconBillboardMatrix.SetMatrixTranspose(matShadowRotate);
        (void) m_cWindIconTechnique.CommitChanges( );

        DrawSingleWindIcon( );

        // make part of the icon
        matShadowRotate.LoadIdentity( );
#ifdef SPEEDTREE_UPVECTOR_Y
        matShadowRotate.Rotate(90.0f, 'x');
        matShadowRotate.Rotate(-800.0f * fTime, 'y');
#else
        matShadowRotate.Rotate(-800.0f * fTime, 'z');
#endif
        (void) m_conWindIconBillboardMatrix.SetMatrixTranspose(matShadowRotate);
        (void) m_cWindIconTechnique.CommitChanges( );

        DrawSingleWindIcon( );

        // main wind
        CIdvState::SetLocalWindEffectBlending(true);    
        (void) m_conWindIconPos.Set3fv(vPos);
        (void) m_conWindIconScale.Set1f(c_fIconSize);
        (void) m_conWindIconColor.Set4f(c_pIconColor[0], c_pIconColor[1], c_pIconColor[2], c_fOpacity);

        idv::Transform matRotate;
        matRotate.Rotate(300.0f * fTime, 'z');

        idv::Transform matBillboard;
        memcpy(matBillboard.m_afData, afModelviewMatrix, 16 * sizeof(float));
        matBillboard.m_afData[3][0] = matBillboard.m_afData[3][1] = matBillboard.m_afData[3][2] = 0.0f;

        idv::Transform matWindIcon;
        matWindIcon = matBillboard * matRotate;

        (void) m_conWindIconBillboardMatrix.SetMatrixTranspose(matWindIcon);
        (void) m_cWindIconTechnique.CommitChanges( );

        DrawSingleWindIcon( );

        matRotate.LoadIdentity( );
        matRotate.Rotate(-800.0f * fTime, 'z');
        matRotate.m_afData[2][3] = 0.1f;
        matWindIcon = matBillboard * matRotate;
        (void) m_conWindIconBillboardMatrix.SetMatrixTranspose(matWindIcon);
        (void) m_cWindIconTechnique.CommitChanges( );

        DrawSingleWindIcon( );
    }

    m_cWindIconTechnique.End( );

    CIdvState::SetRenderStyle(CIdvState::SOLID);
    CIdvState::SetBlending(false);
    CIdvState::SetDepthMask(true);
}

#endif // SPEEDTREE_LOCAL_WIND_EFFECTS


#ifdef SPEEDTREE_WORLD_TRANSLATE

///////////////////////////////////////////////////////////////////////  
//  CEnvironment::AdjustModelviewMatrix

void CEnvironment::AdjustModelviewMatrix(const float afCameraPos[3], const float afProjection[16], const float afModelview[16])
{
    // retain current value to restore later
    memcpy(m_afModelviewProjectionHold, CIdvConstant::GetModelviewProjectionMatrix( ), 16 * sizeof(float));

    idv::Transform matUpdatedModelviewMatrix;
    matUpdatedModelviewMatrix.Set(afModelview);
    matUpdatedModelviewMatrix.Translate(-afCameraPos[0], -afCameraPos[1], -afCameraPos[2]);
    CIdvConstant::UpdateModelviewProjectionMatrix(afProjection, matUpdatedModelviewMatrix);
    m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix( );
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::RestoreModelviewMatrix

void CEnvironment::RestoreModelviewMatrix(void)
{
    m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix(m_afModelviewProjectionHold);
}

#endif // SPEEDTREE_WORLD_TRANSLATE


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::LoadShader

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
bool CEnvironment::LoadShaders(const st_string& strShaderFile)
{
    bool bSuccess = false;

    // setup shader #defines - vector is formatted in pairs of STL strings - first of pair is macro name, second is macro value
    st_vector_string vShaderDefines;
#ifdef SPEEDTREE_UPVECTOR_Y
    vShaderDefines.push_back("SPEEDTREE_UPVECTOR_Y");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_OPENGL
    vShaderDefines.push_back("SPEEDTREE_OPENGL");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_DIRECTX9
    vShaderDefines.push_back("SPEEDTREE_DIRECTX9");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_USE_FOG
    if (m_fFogStart != -1.0f && m_fFogEnd != -1.0f)
    {
        vShaderDefines.push_back("SPEEDTREE_USE_FOG");
        vShaderDefines.push_back("Doesn't matter");
    }
#endif

    // load shader
    st_string strShaderError = m_cEffect.Load(strShaderFile, vShaderDefines);
    if (strShaderError.empty( ))
    {
        // find techniques
        m_cGroundTechnique = m_cEffect.GetTechnique("Ground");
        st_assert(m_cGroundTechnique.IsValid( ));

#ifdef SPEEDTREE_OPENGL
        if (!m_cGroundTechnique.QueryPrograms("GroundVS", "GroundPS"))
            IdvError("Failed to find ground CG programs\n");
#endif

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        m_cWindIconTechnique = m_cEffect.GetTechnique("WindIcon");
        st_assert(m_cWindIconTechnique.IsValid( ));

    #ifdef SPEEDTREE_OPENGL
        if (!m_cWindIconTechnique.QueryPrograms("WindIconVS", "WindIconPS"))
            IdvError("Failed to find wind icon CG programs\n");
    #endif
#endif

        // find shared constants
        (void) m_cEffect.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cEffect.GetConstant(m_conFogColor, "g_vFogColor");
        (void) m_cEffect.GetConstant(m_conFogParams, "g_vFogParams");

        // find ground constants
        (void) m_cEffect.GetConstant(m_conGroundColor, "g_vGroundColor");
#if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
        (void) m_cEffect.GetConstant(m_conGroundTexture, "samGroundMap");
#else
        (void) m_cEffect.GetConstant(m_conGroundTexture, "g_tGroundMap");
#endif

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        // find wind icon constants
        (void) m_cEffect.GetConstant(m_conWindIconBillboardMatrix, "g_mWindIconBillboardMatrix");
        (void) m_cEffect.GetConstant(m_conWindIconScale, "g_fWindIconScale");
        (void) m_cEffect.GetConstant(m_conWindIconPos, "g_vWindIconPos");
        (void) m_cEffect.GetConstant(m_conWindIconColor, "g_vWindIconColor");
    #if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
        (void) m_cEffect.GetConstant(m_conWindIconTexture, "samLocalWindEffect");
    #else
        (void) m_cEffect.GetConstant(m_conWindIconTexture, "g_tLocalWindEffect");
    #endif
#endif

        bSuccess = true;
    }
    else
        IdvError("Failed to load FX file [%s]: %s\n", strShaderFile.c_str( ), strShaderError.c_str( ));

    return bSuccess;
}

#else // !SPEEDTREE_LOAD_BINARY_SHADERS

// PLAYSTATION3 version
bool CEnvironment::LoadShaders(const st_string& strShaderFile)
{
    bool bSuccess = false;

    // take path from make shader location
    st_string strPath = IdvPath(strShaderFile);

    // load compiled ground shaders
    st_string strShaderError = m_cGroundTechnique.LoadBinary(strShaderFile.c_str( ), "GroundVS", "GroundPS");
    if (strShaderError.empty( ))
    {
        // find shared constants (shared with wind icon)
        (void) m_cGroundTechnique.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cGroundTechnique.GetConstant(m_conFogColor, "g_vFogColor", CIdvTechnique::PIXEL_SHADER);
        (void) m_cGroundTechnique.GetConstant(m_conFogParams, "g_vFogParams");

        // find ground constants
        (void) m_cGroundTechnique.GetConstant(m_conGroundColor, "g_vGroundColor", CIdvTechnique::PIXEL_SHADER);
#if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
        (void) m_cGroundTechnique.GetConstant(m_conGroundTexture, "samGroundMap", CIdvTechnique::PIXEL_SHADER);
#else
        (void) m_cGroundTechnique.GetConstant(m_conGroundTexture, "g_tGroundMap", CIdvTechnique::PIXEL_SHADER);
#endif

        bSuccess = true;
    }
    else
        IdvError("Failed to load GroundVS/PS: %s\n", strShaderError.c_str( ));

    // load compiled wind icon shaders
#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
    strShaderError = m_cWindIconTechnique.LoadBinary(strShaderFile.c_str( ), "WindIconVS", "WindIconPS");
    if (strShaderError.empty( ))
    {
        // find wind icon constants
        (void) m_cWindIconTechnique.GetConstant(m_conWindIconBillboardMatrix, "g_mWindIconBillboardMatrix");
        (void) m_cWindIconTechnique.GetConstant(m_conWindIconScale, "g_fWindIconScale");
        (void) m_cWindIconTechnique.GetConstant(m_conWindIconPos, "g_vWindIconPos");
        (void) m_cWindIconTechnique.GetConstant(m_conWindIconColor, "g_vWindIconColor", CIdvTechnique::PIXEL_SHADER);
        (void) m_cWindIconTechnique.GetConstant(m_conWindIconTexture, "samLocalWindEffect", CIdvTechnique::PIXEL_SHADER);

        bSuccess = true;
    }
    else
        IdvError("Failed to load WindIcon.vpo/fpo: %s\n", strShaderError.c_str( ));
#endif

    return bSuccess;
}
#endif


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::InitGround

void CEnvironment::InitGround(void)
{
    int nIndex = 0;
    st_vector_int vIndices;
    for (int i = 0; i < c_nGroundRes - 1; ++i)
    {
        // one row
        for (int j = 0; j < c_nGroundRes; ++j)
        {
            vIndices.push_back(nIndex);
            vIndices.push_back(nIndex + c_nGroundRes);
            ++nIndex;
        }

        // stitch
        if (i < c_nGroundRes - 1)
        {
            int nLastIndexPrevStrip = vIndices.back( );
            int nFirstIndexSecondStrip = nIndex;
            int nSecondIndexSecondStrip = nIndex + c_nGroundRes;
            vIndices.push_back(nLastIndexPrevStrip);
            vIndices.push_back(nFirstIndexSecondStrip);
            vIndices.push_back(nFirstIndexSecondStrip);
            vIndices.push_back(nSecondIndexSecondStrip);
        }
    }

    m_nNumVerts = int(vIndices.size( ));
    m_cGroundGeometry.AddIndices(&vIndices[0], m_nNumVerts);
    m_cGroundGeometry.FinishIndices( );

    m_cGroundGeometry.SetStride(sizeof(SVertex));
    m_cGroundGeometry.SetVertexOffset(4, 0);
    m_cGroundGeometry.SetTexCoordOffset(0, 2, 4 * sizeof(float));
    m_cGroundGeometry.SetMaxNumVertices(c_nGroundRes * c_nGroundRes);
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::InitWindIcons

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)

void CEnvironment::InitWindIcons(void)
{
    m_cWindIconGeometry.TexCoord2(0, 0.0f, 0.0f);
    m_cWindIconGeometry.Vertex3(-0.5f, -0.5f, 0.0f);
    m_cWindIconGeometry.TexCoord2(0, 0.0f, 1.0f);
    m_cWindIconGeometry.Vertex3(-0.5f, 0.5f, 0.0f);
    m_cWindIconGeometry.TexCoord2(0, 1.0f, 0.0f);
    m_cWindIconGeometry.Vertex3(0.5f, -0.5f, 0.0f);
    m_cWindIconGeometry.TexCoord2(0, 1.0f, 1.0f);
    m_cWindIconGeometry.Vertex3(0.5f, 0.5f, 0.0f);
    m_cWindIconGeometry.FinishVertices( );

    m_cWindIconGeometry.AddIndex(0);
    m_cWindIconGeometry.AddIndex(1);
    m_cWindIconGeometry.AddIndex(2);
    m_cWindIconGeometry.AddIndex(3);
    m_cWindIconGeometry.FinishIndices( );
}


///////////////////////////////////////////////////////////////////////  
//  CEnvironment::DrawSingleWindIcon

void CEnvironment::DrawSingleWindIcon(void)
{
    if (m_cWindIconGeometry.BindVertexBuffer(true))
    {
        if (m_cWindIconGeometry.BindIndexBuffer( ))
        {
            (void) m_cWindIconGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLE_STRIP, 0, m_cWindIconGeometry.NumIndices( ));
            (void) m_cWindIconGeometry.UnBindIndexBuffer( );
        }
        (void) m_cWindIconGeometry.UnBindVertexBuffer(true);
    }
}

#endif // SPEEDTREE_LOCAL_WIND_EFFECTS && SPEEDTREE_LOCAL_WIND_DEMO

#endif // SPEEDTREE_EXTRAS
