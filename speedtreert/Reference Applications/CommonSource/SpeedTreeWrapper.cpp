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

#include "SpeedTreeWrapper.h"
#include "SpeedTreeInstance.h"
#include "IdvFilename.h"
#include "IdvVectorMath.h"
#include "IdvShaderManager.h"
#include "LocalWindEngine.h"
#include "IdvRandom.h"
#include "SpeedTreeTimeTracker.h"
#include <cmath>
using namespace std;


///////////////////////////////////////////////////////////////////////
//  Constants

const float c_fWindWeightCompressionRange = 0.98f;
const float c_fWeightRange = 0.98f;


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::CSpeedTreeWrapper

CSpeedTreeWrapper::CSpeedTreeWrapper( ) :
    m_fSideCullRadius(0.0f),
    m_fHeightCullRadius(0.0f),
    m_bHasBranchGeometry(false),
    m_bHasFrondGeometry(false),
    m_bHasLeafCardGeometry(false),
    m_bHasLeafMeshGeometry(false),
    m_bBranchesReceiveShadows(true),
    m_bFrondsReceiveShadows(true),
#ifdef SPEEDTREE_BRANCH_FADING
    m_fBranchFadeDistance(0.2f),
    m_fFrondFadeDistance(0.2f),
#endif
    m_nBranchTriCount(0),
    m_nFrondTriCount(0),
    m_nLeafTriCount(0),
    m_fLeafRockScalar(1.0f),
    m_fLeafRustleScalar(1.0f),
    m_nSortIndex(-1)
{
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::~CSpeedTreeWrapper

CSpeedTreeWrapper::~CSpeedTreeWrapper( )
{
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::LoadSptFile

st_string CSpeedTreeWrapper::LoadSptFile(const char* pSptFilename, unsigned int nSeed, float fSize, float fSizeVariance)
{
    st_string strError;
    m_strName = pSptFilename;

    // load SpeedWind first since we need a wind matrix count before we can compute the tree geometry
    (void) InitSpeedWind( );

    // set number of wind matrices to match SpeedWind
    CSpeedTreeRT::SetNumWindMatrices(c_nNumWindMatricesPerSource);

    // load the tree model
#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::LOAD_AND_COMPUTE, "LoadTree(" + IdvNoPath(pSptFilename) + ")");
#endif
    if (CSpeedTreeRT::LoadTree(pSptFilename))
    {
        IdvReport("      spt: [%s]\n", pSptFilename);

#ifdef SPEEDTREE_TRACK_TIME
        CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::LOAD_AND_COMPUTE, "LoadTree(" + IdvNoPath(pSptFilename) + ")");
#endif

        // make sure SpeedTreeRT generates normals
        SetBranchLightingMethod(CSpeedTreeRT::LIGHT_DYNAMIC);
        SetLeafLightingMethod(CSpeedTreeRT::LIGHT_DYNAMIC);
        SetFrondLightingMethod(CSpeedTreeRT::LIGHT_DYNAMIC);

        // set the wind method to use the GPU
        SetBranchWindMethod(CSpeedTreeRT::WIND_GPU);
        SetLeafWindMethod(CSpeedTreeRT::WIND_GPU);
        SetFrondWindMethod(CSpeedTreeRT::WIND_GPU);

        // override the size, if necessary
        if (fSize >= 0.0f && fSizeVariance >= 0.0f)
            SetTreeSize(fSize, fSizeVariance);

        // generate tree geometry
#ifdef SPEEDTREE_TRACK_TIME
        CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::LOAD_AND_COMPUTE, "Compute(" + IdvNoPath(pSptFilename) + ")");
#endif
        if (Compute(NULL, nSeed))
        {
#ifdef SPEEDTREE_TRACK_TIME
            CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::LOAD_AND_COMPUTE, "Compute(" + IdvNoPath(pSptFilename) + ")");
#endif

            // set the cull radius
            ComputeCullRadius( );

            // make the leaves rock in the wind
            SetLeafRockingState(true);

            // billboard setup
            SetDropToBillboard(true);

            // query & set materials
            m_cBranchMaterial.Set(CSpeedTreeRT::GetBranchMaterial( ));
            m_cLeafMaterial.Set(CSpeedTreeRT::GetLeafMaterial( ));
            m_cFrondMaterial.Set(CSpeedTreeRT::GetFrondMaterial( ));

            // scale ambient values
            GetLightShaderParams(m_sLightScalars);
            m_cBranchMaterial.ScaleAmbient(m_sLightScalars.m_fAmbientScalar);
            m_cLeafMaterial.ScaleAmbient(m_sLightScalars.m_fAmbientScalar);
            m_cFrondMaterial.ScaleAmbient(m_sLightScalars.m_fAmbientScalar);

            // textures (failure doesn't affect bSuccess)
            LoadTextures(IdvPath(pSptFilename));
        }
        else // tree failed to compute
            strError = IdvFormatString("Internal Error: CSpeedTreeRT::Compute() failed for [%s]", pSptFilename);

    }
    else // tree failed to load
        strError = CSpeedTreeRT::GetCurrentError( );

    return strError;
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::InitSpeedWind

bool CSpeedTreeWrapper::InitSpeedWind(void)
{
    bool bSuccess = false;

    // find general wind file; first look for a general wind specific to the SPT file that will be formatted
    // like "RedCedarRT_GeneralWind.ini"; if not found fallback to "GeneralWind.ini" and look in multiple places
    const st_string strWindFilename = "GeneralWind.ini";
    st_string strGeneralWindFilename = CSpeedTreeResource::FindFile(IdvNoPath(IdvNoExtension(m_strName)) + "_" + strWindFilename);
    if (strGeneralWindFilename.empty( ))
        strGeneralWindFilename = CSpeedTreeResource::FindFile(strWindFilename);

    if (!strGeneralWindFilename.empty( ) &&
        m_cGeneralWind.Load(strGeneralWindFilename.c_str( )))
    {
        m_cGeneralWind.SetQuantities(c_nNumWindMatricesPerSource, c_nNumLeafAnglesPerSource);
        bSuccess = true;
    }
    else
        IdvWarning("Failed to load general SpeedWind file [%s]\n", strWindFilename.c_str( ));

    if (bSuccess)
    {
        m_vWindMatrices.resize(c_nNumWindMatricesPerSource);
        m_vWindRustleAngles.resize(c_nNumLeafAnglesPerSource);
        m_vWindRockAngles.resize(c_nNumLeafAnglesPerSource);

        // global strength should be relatively low if SPEEDTREE_LOCAL_WIND_EFFECTS is used; local effects
        // will reach a strength of no more than 1.0, which needs to contrast well with the global strength
#ifdef SPEEDTREE_UPVECTOR_Z
        m_cGeneralWind.SetWindStrengthAndDirection(0.35f, 0.0f, 1.0f, 0.0f);
#endif
#ifdef SPEEDTREE_UPVECTOR_Y
        m_cGeneralWind.SetWindStrengthAndDirection(0.35f, 0.0f, 0.0f, 1.0f);
#endif

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
        // turn off gusting for this demo - it will yield more contract with the local wind sources
        m_cGeneralWind.SetGusting(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
#endif

        for (int i = 0; i < int(m_vWindMatrices.size( )); ++i)
            m_vWindMatrices[i] = m_cGeneralWind.GetWindMatrix((unsigned int) i);
    }
    else
        bSuccess = false;

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::MakeInstance

void CSpeedTreeWrapper::MakeInstance(CSpeedTreeInstance* pInstance)
{
    st_assert(pInstance);

    pInstance->SetParent(this);
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::AdvanceSpeedWind

void CSpeedTreeWrapper::AdvanceSpeedWind(float fTime)
{
    m_cGeneralWind.Advance(fTime, true, false);

    // query matrices to be uploaded during the render
    assert(int(m_vWindMatrices.size( )) == c_nNumWindMatricesPerSource);
    for (int i = 0; i < c_nNumWindMatricesPerSource; ++i)
        m_vWindMatrices[i] = m_cGeneralWind.GetWindMatrix((unsigned int) i);

    // query the rock/rustle angles
    st_assert(int(m_vWindRockAngles.size( )) == c_nNumLeafAnglesPerSource);
    st_assert(int(m_vWindRustleAngles.size( )) == c_nNumLeafAnglesPerSource);
    if (!m_vWindRockAngles.empty( ))
        (void) m_cGeneralWind.GetRockAngles(&m_vWindRockAngles[0]);
    if (!m_vWindRustleAngles.empty( ))
        (void) m_cGeneralWind.GetRustleAngles(&m_vWindRustleAngles[0]);
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::UploadWindMatrices

void CSpeedTreeWrapper::UploadWindMatrices(const CIdvConstant& cMatrices, const CSpeedTreeInstance* pInstance) const
{
    float afMatrices[c_nNumWindMatricesPerSource * 16];

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    if (pInstance && pInstance->GetLocalWind( ))
    {
        SWindEffect* pWind = pInstance->GetLocalWind( );

        st_assert(int(pWind->m_vWindMatrices.size( )) == c_nNumWindMatricesPerSource);
        for (int i = 0; i < c_nNumWindMatricesPerSource; ++i)
        {
            st_assert(pWind->m_vWindMatrices[i]);
            memcpy(afMatrices + i * 16, pWind->m_vWindMatrices[i], 16 * sizeof(float));
        }
        cMatrices.SetMatrix4x4Array(afMatrices, c_nNumWindMatricesPerSource);
    }
    else
    {
#endif
        st_unreferenced_parameter(pInstance);
        st_assert(int(m_vWindMatrices.size( )) == c_nNumWindMatricesPerSource);

        for (int i = 0; i < c_nNumWindMatricesPerSource; ++i)
        {
            st_assert(m_vWindMatrices[i]);
            memcpy(afMatrices + i * 16, m_vWindMatrices[i], 16 * sizeof(float));
        }
        cMatrices.SetMatrix4x4Array(afMatrices, c_nNumWindMatricesPerSource);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    }
#endif
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::UploadLeafWindAngles

void CSpeedTreeWrapper::UploadLeafWindAngles(const CIdvConstant& cLeafAngles, const CSpeedTreeInstance* pInstance) const
{
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    if (pInstance && pInstance->GetLocalWind( ))
    {
        SWindEffect* pWind = pInstance->GetLocalWind( );

        st_assert(int(pWind->m_vWindRockAngles.size( )) == c_nNumLeafAnglesPerSource);
        st_assert(int(pWind->m_vWindRustleAngles.size( )) == c_nNumLeafAnglesPerSource);

        if (m_vLeafAngleUploadTable.empty( ))
            m_vLeafAngleUploadTable.resize(4 * c_nNumLeafAnglesPerSource);
        float* pTablePtr = &m_vLeafAngleUploadTable[0];
        for (int i = 0; i < c_nNumLeafAnglesPerSource; ++i)
        {
            *pTablePtr++ = idv::DegToRad(pWind->m_vWindRockAngles[i]);
            *pTablePtr++ = idv::DegToRad(pWind->m_vWindRustleAngles[i]);
            pTablePtr += 2;
        }
        (void) cLeafAngles.SetArray4f(&m_vLeafAngleUploadTable[0], c_nNumLeafAnglesPerSource);
    }
    else
    {
#endif
        st_unreferenced_parameter(pInstance);
        st_assert(int(m_vWindRockAngles.size( )) == c_nNumLeafAnglesPerSource);
        st_assert(int(m_vWindRustleAngles.size( )) == c_nNumLeafAnglesPerSource);

        // upload leaf angle table
        if (m_vLeafAngleUploadTable.empty( ))
            m_vLeafAngleUploadTable.resize(4 * c_nNumLeafAnglesPerSource);
        float* pTablePtr = &m_vLeafAngleUploadTable[0];
        for (int i = 0; i < c_nNumLeafAnglesPerSource; ++i)
        {
            *pTablePtr++ = idv::DegToRad(m_vWindRockAngles[i]);
            *pTablePtr++ = idv::DegToRad(m_vWindRustleAngles[i]);
            pTablePtr += 2;
        }
        (void) cLeafAngles.SetArray4f(&m_vLeafAngleUploadTable[0], c_nNumLeafAnglesPerSource);
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    }
#endif
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::SetupBranchGeometry

void CSpeedTreeWrapper::SetupBranchGeometry(CIdvTightlyPackedBuffer& cBuffer)
{
    // query vertex attribute data
    CSpeedTreeRT::SGeometry sGeometry;
    GetGeometry(sGeometry, SpeedTree_BranchGeometry);
    const SGeometry::SIndexed& sBranches = sGeometry.m_sBranches;

#ifdef SPEEDTREE_BRANCH_FADING
    // get transition radius
    m_fBranchFadeDistance = sBranches.m_fLodFadeDistance;
#endif

    // are self-shadow coordinates present?
    m_bBranchesReceiveShadows = sBranches.m_pTexCoords[CSpeedTreeRT::TL_SHADOW] != NULL;

    // mark vertex position in composite buffer
    m_sDrawData.m_nBranchVertexDataStart = cBuffer.NumVertices( );

    if (sBranches.m_nNumVertices > 0)
    {
        // attributes are stored a little strangely in an attempt to pack as many in as possible

        // .xyz = coords
        // .w = self-shadow s-texcoord
        st_assert(sBranches.m_pCoords);
        int i = 0;
        for (i = 0; i < sBranches.m_nNumVertices; ++i)
        {
            float fSelfShadowCoord_S = m_bBranchesReceiveShadows ? sBranches.m_pTexCoords[CSpeedTreeRT::TL_SHADOW][i * 2 + 0] : 0.0f;
            cBuffer.Vertex4(sBranches.m_pCoords[i * 3 + 0], sBranches.m_pCoords[i * 3 + 1], sBranches.m_pCoords[i * 3 + 2], fSelfShadowCoord_S);
        }

        // .xyz = normal
        // .w = self-shadow t-texcoord
        st_assert(sBranches.m_pNormals);
        for (i = 0; i < sBranches.m_nNumVertices; ++i)
        {
            float fSelfShadowCoord_T = m_bBranchesReceiveShadows ? sBranches.m_pTexCoords[CSpeedTreeRT::TL_SHADOW][i * 2 + 1] : 0.0f;
            cBuffer.TexCoord4(0, sBranches.m_pNormals[i * 3 + 0], sBranches.m_pNormals[i * 3 + 1], sBranches.m_pNormals[i * 3 + 2], fSelfShadowCoord_T);
        }

        // .xy = diffuse texcoords (every tree must have a diffuse layer - fatal error if not)
        // .zw = wind parameters
        st_assert(sBranches.m_pTexCoords[CSpeedTreeRT::TL_DIFFUSE]);
        st_assert(sBranches.m_pWindMatrixIndices[0] && sBranches.m_pWindWeights[0] && sBranches.m_pWindMatrixIndices[1] && sBranches.m_pWindWeights[1]);
        for (i = 0; i < sBranches.m_nNumVertices; ++i)
        {
            const float* pDiffuseCoords = sBranches.m_pTexCoords[CSpeedTreeRT::TL_DIFFUSE] + i * 2;

            // each vertex has four wind parameters:
            //   - wind matrix indices #1 and #2
            //   - wind weight #1 and #2 (range 0.0 to 1.0)
            //
            // they are uploaded as two parameters: (index1 + weight1) and (index2 + weight2).
            // the weights are scaled back from the [0.0, 1.0] range to something like [0.0, 0.98] so that
            // they will always be the fractional component of the sum.  The scale value is c_fWeightRange.
            //
            // these values are used in the WindEffect*() shader functions in Utility.fx

            // the SpeedTreeRT library should have already clamped the weights to [0.0,1.0]
            st_assert(sBranches.m_pWindWeights[0][i] >= 0.0f && sBranches.m_pWindWeights[0][i] <= 1.0f);
            st_assert(sBranches.m_pWindWeights[1][i] >= 0.0f && sBranches.m_pWindWeights[0][i] <= 1.0f);
            float fWindParam1 = sBranches.m_pWindMatrixIndices[0][i] + sBranches.m_pWindWeights[0][i] * c_fWeightRange;
            float fWindParam2 = sBranches.m_pWindMatrixIndices[1][i] + sBranches.m_pWindWeights[1][i] * c_fWeightRange;
            cBuffer.TexCoord4(1, pDiffuseCoords[0], pDiffuseCoords[1], fWindParam1, fWindParam2);
        }

        // normal-map texcoords
        // .xy = detail texcoords
        // .zw = normal-map texcoords
        for (i = 0; i < sBranches.m_nNumVertices; ++i)
        {
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
            const float* pDetailCoords = sBranches.m_pTexCoords[CSpeedTreeRT::TL_DETAIL] + i * 2;
#else
            float pDetailCoords[2] = { 0.0f, 0.0f };
#endif
#ifdef SPEEDTREE_BRANCH_NORMAL_MAPPING
            const float* pNormalMapCoords = sBranches.m_pTexCoords[CSpeedTreeRT::TL_NORMAL] + i * 2;
#else
            float pNormalMapCoords[2] = { 0.0f, 0.0f };
#endif
            cBuffer.TexCoord4(2, pDetailCoords[0], pDetailCoords[1], pNormalMapCoords[0], pNormalMapCoords[1]);
        }

        // tangents (binormals are derived in the vertex shader)
        // .xyz = tangent
        // .w = lod fade hint
        for (i = 0; i < sBranches.m_nNumVertices; ++i)
        {
#ifdef SPEEDTREE_BRANCH_NORMAL_MAPPING
            st_assert(sBranches.m_pTangents);
            float afTexCoords[ ] = 
            { 
                sBranches.m_pTangents[i * 3 + 0],
                sBranches.m_pTangents[i * 3 + 1],
                sBranches.m_pTangents[i * 3 + 2]
#ifdef SPEEDTREE_BRANCH_FADING
                ,sBranches.m_pLodFadeHints[i]
#endif
            };
#else // SPEEDTREE_BRANCH_NORMAL_MAPPING
            float afTexCoords[ ] = 
            { 
                0.0f, 0.0f, 0.0f
#ifdef SPEEDTREE_BRANCH_FADING
                ,sBranches.m_pLodFadeHints[i]
#endif
            };
#endif // SPEEDTREE_BRANCH_NORMAL_MAPPING

#ifdef SPEEDTREE_BRANCH_FADING
            cBuffer.TexCoord4v(3, afTexCoords);
#else
            cBuffer.TexCoord3v(3, afTexCoords);
#endif
        }

        // setup indices
        int nNumLods = GetNumBranchLodLevels( );
        if (nNumLods > 0)
        {
            m_sDrawData.m_pBranchIndexDataStart = st_new_array<int>(nNumLods, "CSpeedTreeWrapper::int[]");
            m_sDrawData.m_pBranchStripLengths = st_new_array<int>(nNumLods, "CSpeedTreeWrapper::int[]");

            for (int nLod = 0; nLod < nNumLods; ++nLod)
            {
                m_sDrawData.m_pBranchIndexDataStart[nLod] = cBuffer.NumIndices( );

                st_assert(sBranches.m_pNumStrips);
                if (sBranches.m_pNumStrips[nLod] == 1)
                {
                    st_assert(m_sDrawData.m_pBranchStripLengths);
                    st_assert(sBranches.m_pStripLengths[nLod]);
                    m_sDrawData.m_pBranchStripLengths[nLod] = sBranches.m_pStripLengths[nLod][0];

                    int nNumVertsInStrip = sBranches.m_pStripLengths[nLod][0];
                    if (nNumVertsInStrip > 2)
                        m_bHasBranchGeometry = true;
                    for (i = 0; i < nNumVertsInStrip; ++i)
                    {
                        st_assert(sBranches.m_pStrips[nLod][0][i] > -1 && sBranches.m_pStrips[nLod][0][i] < sBranches.m_nNumVertices);
                        cBuffer.AddIndex(sBranches.m_pStrips[nLod][0][i] + m_sDrawData.m_nBranchVertexDataStart);
                    }
                }
                else
                    m_sDrawData.m_pBranchStripLengths[nLod] = 0;
            }
        }
    }

    m_nBranchTriCount = GetNumBranchTriangles( );
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::SetupFrondGeometry

void CSpeedTreeWrapper::SetupFrondGeometry(CIdvTightlyPackedBuffer& cBuffer)
{
    // query vertex attribute data
    CSpeedTreeRT::SGeometry sGeometry;
    GetGeometry(sGeometry, SpeedTree_FrondGeometry);
    const SGeometry::SIndexed& sFronds = sGeometry.m_sFronds;

#ifdef SPEEDTREE_BRANCH_FADING
    // get transition radius
    m_fFrondFadeDistance = sFronds.m_fLodFadeDistance;
#endif

    // are self-shadow coordinates present?
    m_bFrondsReceiveShadows = sFronds.m_pTexCoords[CSpeedTreeRT::TL_SHADOW] != NULL;

    // mark vertex position in composite buffer
    m_sDrawData.m_nFrondVertexDataStart = cBuffer.NumVertices( );

    if (sFronds.m_nNumVertices > 0)
    {
        // .xyz = coords
        // .w = self-shadow s-texcoord
        st_assert(sFronds.m_pCoords);
        int i = 0;
        for (i = 0; i < sFronds.m_nNumVertices; ++i)
        {
            float fSelfShadowCoord_S = m_bFrondsReceiveShadows ? sFronds.m_pTexCoords[CSpeedTreeRT::TL_SHADOW][i * 2 + 0] : 0.0f;
            cBuffer.Vertex4(sFronds.m_pCoords[i * 3 + 0], sFronds.m_pCoords[i * 3 + 1], sFronds.m_pCoords[i * 3 + 2], fSelfShadowCoord_S);
        }

        // .xyz = normal
        // .w = self-shadow t-texcoord
        st_assert(sFronds.m_pNormals);
        for (i = 0; i < sFronds.m_nNumVertices; ++i)
        {
            float fSelfShadowCoord_T = m_bFrondsReceiveShadows ? sFronds.m_pTexCoords[CSpeedTreeRT::TL_SHADOW][i * 2 + 1] : 0.0f;
            cBuffer.TexCoord4(0, sFronds.m_pNormals[i * 3 + 0], sFronds.m_pNormals[i * 3 + 1], sFronds.m_pNormals[i * 3 + 2], fSelfShadowCoord_T);
        }

        // .xy = diffuse texcoords (every tree must have a diffuse layer - fatal error if not)
        // .zw = wind parameters
        st_assert(sFronds.m_pTexCoords[CSpeedTreeRT::TL_DIFFUSE]);
        st_assert(sFronds.m_pWindMatrixIndices[0] && sFronds.m_pWindWeights[0] && sFronds.m_pWindMatrixIndices[1] && sFronds.m_pWindWeights[1]);
        for (i = 0; i < sFronds.m_nNumVertices; ++i)
        {
            const float* pDiffuseCoords = sFronds.m_pTexCoords[CSpeedTreeRT::TL_DIFFUSE] + i * 2;

            // each vertex has four wind parameters:
            //   - wind matrix indices #1 and #2
            //   - wind weight #1 and #2 (range 0.0 to 1.0)
            //
            // they are uploaded as two parameters: (index1 + weight1) and (index2 + weight2).
            // the weights are scaled back from the [0.0, 1.0] range to something like [0.0, 0.98] so that
            // they will always be the fractional component of the sum.  The scale value is c_fWeightRange.
            //
            // these values are used in the WindEffect*() shader functions in Utility.fx

            // the SpeedTreeRT library should have already clamped the weights to [0.0,1.0]
            st_assert(sFronds.m_pWindWeights[0][i] >= 0.0f && sFronds.m_pWindWeights[0][i] <= 1.0f);
            st_assert(sFronds.m_pWindWeights[1][i] >= 0.0f && sFronds.m_pWindWeights[0][i] <= 1.0f);
            float fWindParam1 = sFronds.m_pWindMatrixIndices[0][i] + sFronds.m_pWindWeights[0][i] * c_fWeightRange;
            float fWindParam2 = sFronds.m_pWindMatrixIndices[1][i] + sFronds.m_pWindWeights[1][i] * c_fWeightRange;
            cBuffer.TexCoord4(1, pDiffuseCoords[0], pDiffuseCoords[1], fWindParam1, fWindParam2);
        }

#if defined(SPEEDTREE_BRANCH_FADING) || defined(SPEEDTREE_FROND_NORMAL_MAPPING)
        for (i = 0; i < sFronds.m_nNumVertices; ++i)
        {
#ifdef SPEEDTREE_BRANCH_FADING
            st_assert(sFronds.m_pLodFadeHints);
            float fFadeHint = sFronds.m_pLodFadeHints[i];
#else
            float fFadeHint = -1.0f;
#endif
#ifdef SPEEDTREE_FROND_NORMAL_MAPPING
            const float* pTangent = sFronds.m_pTangents + i * 3;
#else
            const float pTangent[3] = { 0.0f, 0.0f, 0.0f };
#endif
            const float afLayerData[4] = { pTangent[0], pTangent[1], pTangent[2], fFadeHint };
            cBuffer.TexCoord4v(2, afLayerData);
        }
#endif

        // query index data
        int nNumLods = GetNumFrondLodLevels( );
        if (nNumLods > 0)
        {
            m_sDrawData.m_pFrondIndexDataStart = st_new_array<int>(nNumLods, "CSpeedTreeWrapper::int[]");
            m_sDrawData.m_pFrondStripLengths = st_new_array<int>(nNumLods, "CSpeedTreeWrapper::int[]");
            for (int nLod = 0; nLod < nNumLods; ++nLod)
            {
                m_sDrawData.m_pFrondIndexDataStart[nLod] = cBuffer.NumIndices( );

                st_assert(sFronds.m_pNumStrips);
                if (sFronds.m_pNumStrips[nLod] == 1)
                {
                    st_assert(m_sDrawData.m_pFrondStripLengths);
                    st_assert(sFronds.m_pStripLengths[nLod]);
                    m_sDrawData.m_pFrondStripLengths[nLod] = sFronds.m_pStripLengths[nLod][0];

                    int nNumVertsInStrip = sFronds.m_pStripLengths[nLod][0];
                    if (nNumVertsInStrip > 2)
                        m_bHasFrondGeometry = true;
                    for (i = 0; i < nNumVertsInStrip; ++i)
                    {
                        st_assert(sFronds.m_pStrips[nLod][0][i] > -1 && sFronds.m_pStrips[nLod][0][i] < sFronds.m_nNumVertices);
                        cBuffer.AddIndex(sFronds.m_pStrips[nLod][0][i] + m_sDrawData.m_nFrondVertexDataStart);
                    }
                }
                else
                    m_sDrawData.m_pFrondStripLengths[nLod] = 0;
            }
        }
    }

    m_nFrondTriCount = GetNumFrondTriangles( );
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::SetupBillboardGeometry

void CSpeedTreeWrapper::SetupBillboardGeometry(int nTexCoordsTableOffset)
{
    CSpeedTreeRT::SGeometry sGeometry;
    GetGeometry(sGeometry, SpeedTree_BillboardGeometry);
    SetLodLevel(0.0f);
    UpdateBillboardGeometry(sGeometry);

    // setup vertical billboards
    {
        // init the static parts of the billboard struct
        SSpeedTreeBillboard::SVertex* pVertex = &m_cVertBillboardVertices.m_sVert0;

        // OpenGL and Xenon both support quad primitive rendering - standard DirectX 9.0c does not
        const CSpeedTreeRT::SLightShaderParams& sLightScales = GetLightScales( );
#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
        for (int i = 0; i < 4; ++i)
        {
            // cluster corner
            pVertex->m_afPos[3] = float(i);

            // width & height
            pVertex->m_afTexCoord0[0] = sGeometry.m_s360Billboard.m_fWidth;
            pVertex->m_afTexCoord0[1] = sGeometry.m_s360Billboard.m_fHeight;

            // 360 billboard texcoord table offset
            pVertex->m_afMiscParams[1] = float(nTexCoordsTableOffset);
            pVertex->m_afMiscParams[2] = float(sGeometry.m_s360Billboard.m_nNumImages);
            pVertex->m_afMiscParams[3] = sGeometry.m_s360Billboard.m_fTransitionPercent;

            // light adjustments
            pVertex->m_afLightAdjusts[0] = sLightScales.m_fBillboardBrightSideLightScalar * sLightScales.m_fGlobalLightScalar;
            pVertex->m_afLightAdjusts[1] = sLightScales.m_fBillboardDarkSideLightScalar * sLightScales.m_fGlobalLightScalar;
            pVertex->m_afLightAdjusts[2] = sLightScales.m_fBillboardAmbientScalar;

            ++pVertex;
        }
#endif

#if SPEEDTREE_DIRECTX9
        const int anVertIndices[6] = { 0, 1, 2, 0, 2, 3 };

        for (int i = 0; i < 6; ++i)
        {
            // cluster corner
            pVertex->m_afPos[3] = float(anVertIndices[i]);

            // width & height
            pVertex->m_afTexCoord0[0] = sGeometry.m_s360Billboard.m_fWidth;
            pVertex->m_afTexCoord0[1] = sGeometry.m_s360Billboard.m_fHeight;

            // 360 billboard texcoord table offset
            pVertex->m_afMiscParams[1] = float(nTexCoordsTableOffset);
            pVertex->m_afMiscParams[2] = float(sGeometry.m_s360Billboard.m_nNumImages);
            pVertex->m_afMiscParams[3] = sGeometry.m_s360Billboard.m_fTransitionPercent;

            // light adjustments
            pVertex->m_afLightAdjusts[0] = sLightScales.m_fBillboardBrightSideLightScalar * sLightScales.m_fGlobalLightScalar;
            pVertex->m_afLightAdjusts[1] = sLightScales.m_fBillboardDarkSideLightScalar * sLightScales.m_fGlobalLightScalar;
            pVertex->m_afLightAdjusts[2] = sLightScales.m_fBillboardAmbientScalar;

            ++pVertex;
        }
#endif
    }

    // setup horizontal billboards
#ifdef SPEEDTREE_HORZ_BILLBOARDS
    {
        // make a copy of the horizontal billboard (it's static, so one copy one time will do it)
        m_sHorzBillboard = sGeometry.m_sHorzBillboard;
        if (m_sHorzBillboard.m_pCoords)
        {
            // init the static parts of the billboard struct
            SSpeedTreeBillboard::SVertex* pVertex = &m_cHorzBillboardVertices.m_sVert0;

            // OpenGL and Xenon both support quad primitive rendering - standard DirectX 9.0c does not
            const CSpeedTreeRT::SLightShaderParams& sLightScales = GetLightScales( );
#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
            // the four sides of the billboard
            st_assert(m_sHorzBillboard.m_pCoords);

            for (int i = 0; i < 4; ++i)
            {
                // corner & height
#ifdef SPEEDTREE_UPVECTOR_Y
                pVertex->m_afPos[3] = m_sHorzBillboard.m_pCoords[1];
                pVertex->m_afTexCoord0[0] = m_sHorzBillboard.m_pCoords[i * 3 + 0];
                pVertex->m_afTexCoord0[1] = m_sHorzBillboard.m_pCoords[i * 3 + 2];
#else
                pVertex->m_afPos[3] = m_sHorzBillboard.m_pCoords[2];
                pVertex->m_afTexCoord0[0] = m_sHorzBillboard.m_pCoords[i * 3 + 0];
                pVertex->m_afTexCoord0[1] = m_sHorzBillboard.m_pCoords[i * 3 + 1];
#endif

                // 360 billboard texcoord table offset
                pVertex->m_afMiscParams[1] = m_sHorzBillboard.m_afTexCoords[i * 2];
                pVertex->m_afMiscParams[2] = m_sHorzBillboard.m_afTexCoords[i * 2 + 1];
                pVertex->m_afMiscParams[3] = sGeometry.m_s360Billboard.m_fTransitionPercent;

                // light adjustments
                pVertex->m_afLightAdjusts[0] = sLightScales.m_fBillboardBrightSideLightScalar * sLightScales.m_fGlobalLightScalar;
                pVertex->m_afLightAdjusts[1] = sLightScales.m_fBillboardDarkSideLightScalar * sLightScales.m_fGlobalLightScalar;
                pVertex->m_afLightAdjusts[2] = sLightScales.m_fBillboardAmbientScalar;

                ++pVertex;
            }
#endif // SPEEDTREE_OPENGL | _XBOX

#ifdef SPEEDTREE_DIRECTX9
            const int anVertIndices[6] = { 0, 1, 2, 0, 2, 3 };

            for (int i = 0; i < 6; ++i)
            {
                int nIndex = anVertIndices[i];

                // corner & height
#ifdef SPEEDTREE_UPVECTOR_Y
                pVertex->m_afPos[3] = m_sHorzBillboard.m_pCoords[1];
                pVertex->m_afTexCoord0[0] = m_sHorzBillboard.m_pCoords[nIndex * 3 + 0];
                pVertex->m_afTexCoord0[1] = m_sHorzBillboard.m_pCoords[nIndex * 3 + 2];
#else
                pVertex->m_afPos[3] = m_sHorzBillboard.m_pCoords[2];
                pVertex->m_afTexCoord0[0] = m_sHorzBillboard.m_pCoords[nIndex * 3 + 0];
                pVertex->m_afTexCoord0[1] = m_sHorzBillboard.m_pCoords[nIndex * 3 + 1];
#endif

                // 360 billboard texcoord table offset
                pVertex->m_afMiscParams[1] = m_sHorzBillboard.m_afTexCoords[nIndex * 2];
                pVertex->m_afMiscParams[2] = m_sHorzBillboard.m_afTexCoords[nIndex * 2 + 1];
                pVertex->m_afMiscParams[3] = sGeometry.m_s360Billboard.m_fTransitionPercent;

                // light adjustments
                pVertex->m_afLightAdjusts[0] = sLightScales.m_fBillboardBrightSideLightScalar * sLightScales.m_fGlobalLightScalar;
                pVertex->m_afLightAdjusts[1] = sLightScales.m_fBillboardDarkSideLightScalar * sLightScales.m_fGlobalLightScalar;
                pVertex->m_afLightAdjusts[2] = sLightScales.m_fBillboardAmbientScalar;

                ++pVertex;
            }
#endif // SPEEDTREE_DIRECTX9
        }
    }
#endif // SPEEDTREE_HORZ_BILLBOARDS

    // init the dynamic parts of the billboard struct with something
    const float afOrigin[3] = { 0.0f, 0.0f, 0.0f };
    m_cVertBillboardVertices.UpdateVertical(afOrigin, 0.0f, 0.0f, 1.0f);

    // setup the 360 texcoord table for quick shader uploads
    m_sDrawData.m_nNum360Billboards = sGeometry.m_s360Billboard.m_nNumImages;
    if (m_sDrawData.m_nNum360Billboards > 0)
    {
        float* pVecPtr = m_sDrawData.m_pTexCoords360 = st_new_array<float>(m_sDrawData.m_nNum360Billboards * 4, "CSpeedTreeWrapper::float[]");
        for (int i = 0; i < m_sDrawData.m_nNum360Billboards; ++i)
        {
            // order is max_s, max_t, width_s, height_t
            *pVecPtr++ = sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8];
            *pVecPtr++ = sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8 + 1];

            *pVecPtr++ = sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8] - sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8 + 4];
            *pVecPtr++ = sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8 + 1] - sGeometry.m_s360Billboard.m_pTexCoordTable[i * 8 + 5];
        }
    }
    else
        IdvWarning("No billboard images found in [%s]", GetName( ).c_str( ));
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::GetTriangleCounts

void CSpeedTreeWrapper::GetTriangleCounts(int& nBranch, int& nFrond, int& nLeaves) const
{
    nBranch = m_nBranchTriCount;
    nFrond = m_nFrondTriCount;
    nLeaves = m_nLeafTriCount;
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::LoadTextures

void CSpeedTreeWrapper::LoadTextures(const st_string& strTexturePath)
{
    // query the textures from RT
    CSpeedTreeRT::SMapBank sMapBank;
    GetMapBank(sMapBank);

    // try to load any references textures
    for (int nLayer = CSpeedTreeRT::TL_DIFFUSE; nLayer < CSpeedTreeRT::TL_SHADOW; ++nLayer)
    {
        // branches
        st_string strTextureFilename = IdvNoPath(sMapBank.m_pBranchMaps[nLayer]);
        if (!strTextureFilename.empty( ))
        {
            st_string strFullPath = strTexturePath + strTextureFilename;

            // this sample is only looking for TL_DIFFUSE and TL_NORMAL, but your app can use any of the layers
            if (nLayer == TL_DIFFUSE || nLayer == TL_NORMAL)
            {
                if (!m_texBranchMaps[nLayer].Load(strFullPath))
                {
                    IdvWarning("Failed to load branch layer [%s] texture: '%s' for [%s]", GetTextureLayerName(ETextureLayers(nLayer)), strFullPath.c_str( ), m_strName.c_str( ));
                    // load fallback texture
                    if (nLayer == TL_DIFFUSE)
                        m_texBranchMaps[nLayer].LoadWhite( );
                    else if (nLayer == TL_NORMAL)
                        m_texBranchMaps[nLayer].LoadSolidRGBATexture("flat_normal_map", 0x7f7fffff);
                }
            }
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
            else if (nLayer == TL_DETAIL)
            {
                if (!m_texBranchMaps[nLayer].Load(strFullPath))
                {
                    IdvWarning("Failed to load branch layer [%s] texture: '%s' for [%s]", GetTextureLayerName(ETextureLayers(nLayer)), strFullPath.c_str( ), m_strName.c_str( ));
                    // load fallback texture
                    m_texBranchMaps[nLayer].LoadSolidRGBATexture("null_detail_map", 0xffffff00);
                }
            }
#endif
            else
                IdvWarning("This app is configured to ignore branch layer [%s] '%s' for [%s]", 
                    GetTextureLayerName(ETextureLayers(nLayer)), strFullPath.c_str( ), m_strName.c_str( ));
        }
    }
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::FillMissingTexcoords
//
//  Because the three basic geometry types (leaves, branches, & fronds) each
//  share their respective vertex buffers, it's important that each tree
//  have the same vertex attributes.  If an expected layer is missing, some
//  sort of dummy/filler data is provided here, and a warning is issued.

void CSpeedTreeWrapper::FillMissingTexcoords(CIdvTightlyPackedBuffer& cBuffer, const st_string& strLayerName, int nLayer, int nNumCoords, int nNumVerts)
{
    IdvWarning("Missing texcoords for %s in [%s]", strLayerName.c_str( ), m_strName.c_str( ));

    st_vector_float vEmptyLayer(nNumVerts * nNumCoords, 0.0f);
    cBuffer.AddTexCoords(nNumVerts, nLayer, nNumCoords, &vEmptyLayer[0]);
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::SetupLeafCardGeometry

void CSpeedTreeWrapper::SetupLeafCardGeometry(CIdvTightlyPackedBuffer& cBuffer)
{
    const int nNumLeafLods = GetNumLeafLodLevels( );
    m_sDrawData.m_nLeafNumLods = nNumLeafLods;
    m_sDrawData.m_pLeafCardVertexDataStart = st_new_array<int>(nNumLeafLods, "CSpeedTreeWrapper::int[]");
    m_sDrawData.m_pLeafCardVertexDataLengths = st_new_array<int>(nNumLeafLods, "CSpeedTreeWrapper::int[]");

    CSpeedTreeRT::SGeometry sGeometry;
    GetGeometry(sGeometry, SpeedTree_LeafGeometry);
    for (int nLod = 0; nLod < nNumLeafLods; ++nLod)
    {
        const SGeometry::SLeaf& sLeaves = sGeometry.m_pLeaves[nLod];

        // grab these parameters for shader uploading later
        if (nLod == 0)
        {
            m_fLeafRockScalar = sLeaves.m_fLeafRockScalar;
            m_fLeafRustleScalar = sLeaves.m_fLeafRustleScalar;
        }

        const int nNumLeaves = sLeaves.m_nNumLeaves;
        m_sDrawData.m_pLeafCardVertexDataStart[nLod] = cBuffer.NumVertices( );

        // make sure the required components are intact
        st_assert(sLeaves.m_pCards);
        st_assert(sLeaves.m_pWindMatrixIndices[0] && sLeaves.m_pWindMatrixIndices[1] && sLeaves.m_pWindWeights[0] && sLeaves.m_pWindWeights[1]);

        // OpenGL and Xenon both support quad primitive rendering - standard DirectX 9.0c does not
#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
        int nNumLeafCards = 0;
        for (int nLeaf = 0; nLeaf < nNumLeaves; ++nLeaf)
        {
            const SGeometry::SLeaf::SCard* pCard = sLeaves.m_pCards + sLeaves.m_pLeafCardIndices[nLeaf];
            if (!pCard->m_pMesh)
            {
                ++nNumLeafCards;
                m_bHasLeafCardGeometry = true;

                for (int nCorner = 0; nCorner < 4; ++nCorner)
                {
                    // each vertex has four wind parameters:
                    //   - wind matrix indices #1 and #2
                    //   - wind weight #1 and #2 (range 0.0 to 1.0)
                    //
                    // they are uploaded as two parameters: (index1 + weight1) and (index2 + weight2).
                    // the weights are scaled back from the [0.0, 1.0] range to something like [0.0, 0.98] so that
                    // they will always be the fractional component of the sum.  The scale value is c_fWeightRange.
                    //
                    // these values are used in the WindEffect*() shader functions in Utility.fx

                    float fWindParam1 = sLeaves.m_pWindMatrixIndices[0][nLeaf] + sLeaves.m_pWindWeights[0][nLeaf] * c_fWeightRange;
                    float fWindParam2 = sLeaves.m_pWindMatrixIndices[1][nLeaf] + sLeaves.m_pWindWeights[1][nLeaf] * c_fWeightRange;
                    cBuffer.TexCoord4(0, pCard->m_pTexCoords[nCorner * 2], pCard->m_pTexCoords[nCorner * 2 + 1], fWindParam1, fWindParam2);

                    // tex layer 1: .x = width, .y = height, .z = pivot x, .w = pivot.y
                    cBuffer.TexCoord4(1, pCard->m_fWidth, pCard->m_fHeight, pCard->m_afPivotPoint[0] - 0.5f, pCard->m_afPivotPoint[1] - 0.5f);

                    // tex layer 2: .x = angle.x, .y = angle.y, .z = leaf angle index [0,c_nNumLeafAnglesPerSource-1], .w = dimming
                    cBuffer.TexCoord4(2, idv::DegToRad(pCard->m_afAngleOffsets[0]), idv::DegToRad(pCard->m_afAngleOffsets[1]),
                                         float(nLeaf % c_nNumLeafAnglesPerSource), sLeaves.m_pDimming[nLeaf]);

#ifdef SPEEDTREE_LEAF_NORMAL_MAPPING
                    // tangent for normal mapping
                    cBuffer.TexCoord3v(3, sLeaves.m_pTangents + nLeaf * 12 + nCorner * 3);
#endif

                    // normal
                    cBuffer.Normalv(sLeaves.m_pNormals + nLeaf * 12 + nCorner * 3);

                    // coordinate
                    cBuffer.Vertex4(sLeaves.m_pCenterCoords[nLeaf * 3 + 0], 
                                    sLeaves.m_pCenterCoords[nLeaf * 3 + 1], 
                                    sLeaves.m_pCenterCoords[nLeaf * 3 + 2], float(nCorner));
                }
            }
        }
        m_sDrawData.m_pLeafCardVertexDataLengths[nLod] = 4 * nNumLeafCards;
#endif

        // Standard DirectX 9.0c does not support quad primitive rendering so we'll need to setup a triangle list
#ifdef SPEEDTREE_DIRECTX9
        const int anVertIndices[6] = { 0, 1, 2, 0, 2, 3 };

        int nNumLeafCards = 0;
        for (int nLeaf = 0; nLeaf < nNumLeaves; ++nLeaf)
        {
            const SGeometry::SLeaf::SCard* pCard = sLeaves.m_pCards + sLeaves.m_pLeafCardIndices[nLeaf];
            if (!pCard->m_pMesh)
            {
                ++nNumLeafCards;
                m_bHasLeafCardGeometry = true;

                for (int nVert = 0; nVert < 6; ++nVert)
                {
                    int nCorner = anVertIndices[nVert];

                    // each vertex has four wind parameters:
                    //   - wind matrix indices #1 and #2
                    //   - wind weight #1 and #2 (range 0.0 to 1.0)
                    //
                    // they are uploaded as two parameters: (index1 + weight1) and (index2 + weight2).
                    // the weights are scaled back from the [0.0, 1.0] range to something like [0.0, 0.98] so that
                    // they will always be the fractional component of the sum.  The scale value is c_fWeightRange.
                    //
                    // these values are used in the WindEffect*() shader functions in Utility.fx

                    float fWindParam1 = sLeaves.m_pWindMatrixIndices[0][nLeaf] + sLeaves.m_pWindWeights[0][nLeaf] * c_fWeightRange;
                    float fWindParam2 = sLeaves.m_pWindMatrixIndices[1][nLeaf] + sLeaves.m_pWindWeights[1][nLeaf] * c_fWeightRange;
                    cBuffer.TexCoord4(0, pCard->m_pTexCoords[nCorner * 2], pCard->m_pTexCoords[nCorner * 2 + 1], fWindParam1, fWindParam2);

                    // tex layer 1: .x = width, .y = height, .z = pivot x, .w = pivot.y
                    cBuffer.TexCoord4(1, pCard->m_fWidth, pCard->m_fHeight, pCard->m_afPivotPoint[0] - 0.5f, pCard->m_afPivotPoint[1] - 0.5f);

                    // tex layer 2: .x = angle.x, .y = angle.y, .z = leaf angle index [0,c_nNumLeafAnglesPerSource-1], .w = dimming
                    cBuffer.TexCoord4(2, idv::DegToRad(pCard->m_afAngleOffsets[0]), idv::DegToRad(pCard->m_afAngleOffsets[1]),
                                         float(nLeaf % c_nNumLeafAnglesPerSource), sLeaves.m_pDimming[nLeaf]);

#ifdef SPEEDTREE_LEAF_NORMAL_MAPPING
                    // tangent for normal mapping
                    cBuffer.TexCoord3v(3, sLeaves.m_pTangents + nLeaf * 12 + nCorner * 3);
#endif

                    // normal
                    cBuffer.Normalv(sLeaves.m_pNormals + nLeaf * 12 + nCorner * 3);

                    // coordinate
                    cBuffer.Vertex4(sLeaves.m_pCenterCoords[nLeaf * 3 + 0], sLeaves.m_pCenterCoords[nLeaf * 3 + 1], sLeaves.m_pCenterCoords[nLeaf * 3 + 2], float(nCorner));
                }
            }
        }
        m_sDrawData.m_pLeafCardVertexDataLengths[nLod] = 6 * nNumLeafCards;
#endif
    }

    m_nLeafTriCount = GetNumLeafTriangles( );
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::SetupLeafMeshGeometry

void CSpeedTreeWrapper::SetupLeafMeshGeometry(CIdvTightlyPackedBuffer& cBuffer)
{
    CSpeedTreeRT::SGeometry sGeometry;
    GetGeometry(sGeometry, SpeedTree_LeafGeometry);

    if (sGeometry.m_nNumLeafLods > 0)
    {
        m_sDrawData.m_pLeafMeshIndexDataStart = st_new_array<int>(sGeometry.m_nNumLeafLods, "CSpeedTreeWrapper::int[]");
        m_sDrawData.m_pLeafMeshTriListLengths = st_new_array<int>(sGeometry.m_nNumLeafLods, "CSpeedTreeWrapper::int[]");

        for (int nLod = 0; nLod < sGeometry.m_nNumLeafLods; ++nLod)
        {
            m_sDrawData.m_pLeafMeshIndexDataStart[nLod] = cBuffer.NumIndices( );

            const CSpeedTreeRT::SGeometry::SLeaf* pLod = sGeometry.m_pLeaves + nLod;

            m_sDrawData.m_pLeafMeshTriListLengths[nLod] = 0;
            for (int nLeaf = 0; nLeaf < pLod->m_nNumLeaves; ++nLeaf)
            {
                const CSpeedTreeRT::SGeometry::SLeaf::SCard* pCard = pLod->m_pCards + pLod->m_pLeafCardIndices[nLeaf];
                const CSpeedTreeRT::SGeometry::SLeaf::SMesh* pMesh = pCard->m_pMesh;

                // does this cluster have a mesh associated with it?
                if (pMesh)
                {
                    const int c_nVertexTableStart = cBuffer.NumVertices( );

                    // setup the vertex attributes
                    for (int nVertex = 0; nVertex < pMesh->m_nNumVertices; ++nVertex)
                    {
                        // each vertex has four wind parameters:
                        //   - wind matrix indices #1 and #2
                        //   - wind weight #1 and #2 (range 0.0 to 1.0)
                        //
                        // they are uploaded as two parameters: (index1 + weight1) and (index2 + weight2).
                        // the weights are scaled back from the [0.0, 1.0] range to something like [0.0, 0.98] so that
                        // they will always be the fractional component of the sum.  The scale value is c_fWeightRange.
                        //
                        // these values are used in the WindEffect*() shader functions in Utility.fx

                        float fWindParam1 = pLod->m_pWindMatrixIndices[0][nLeaf] + pLod->m_pWindWeights[0][nLeaf] * c_fWeightRange;
                        float fWindParam2 = pLod->m_pWindMatrixIndices[1][nLeaf] + pLod->m_pWindWeights[1][nLeaf] * c_fWeightRange;

                        // tex layer 0: .xy = diffuse texcoords, .z = leaf angle index [0,c_nNumLeafAnglesPerSource-1], .w = dimming
                        cBuffer.TexCoord4(0, pMesh->m_pTexCoords[nVertex * 2], pMesh->m_pTexCoords[nVertex * 2 + 1],
                                             float(nLeaf % c_nNumLeafAnglesPerSource), pLod->m_pDimming[nLeaf]);

                        // orientation vectors
#ifdef SPEEDTREE_UPVECTOR_Y
                        cBuffer.TexCoord3(1, -pLod->m_pTangents[nLeaf * 12 + 0], pLod->m_pNormals[nLeaf * 12 + 0], pLod->m_pBinormals[nLeaf * 12 + 0]);
                        cBuffer.TexCoord3(2, -pLod->m_pTangents[nLeaf * 12 + 2], pLod->m_pNormals[nLeaf * 12 + 2], pLod->m_pBinormals[nLeaf * 12 + 2]);
#else
                        cBuffer.TexCoord3(1, pLod->m_pTangents[nLeaf * 12 + 0], pLod->m_pBinormals[nLeaf * 12 + 0], pLod->m_pNormals[nLeaf * 12 + 0]);
                        cBuffer.TexCoord3(2, pLod->m_pTangents[nLeaf * 12 + 2], pLod->m_pBinormals[nLeaf * 12 + 2], pLod->m_pNormals[nLeaf * 12 + 2]);
#endif

                        // offset (used to position the mesh on the tree)
                        cBuffer.TexCoord4(3, pLod->m_pCenterCoords[nLeaf * 3 + 0], pLod->m_pCenterCoords[nLeaf * 3 + 1], pLod->m_pCenterCoords[nLeaf * 3 + 2], fWindParam2);

#ifdef SPEEDTREE_LEAF_NORMAL_MAPPING
                        // tangent for normal mapping
                        cBuffer.TexCoord3v(4, pMesh->m_pTangents + nVertex * 3);
#endif

                        // normal
                        cBuffer.Normalv(pMesh->m_pNormals + nVertex * 3);

                        // coordinate (3d coord of leaf mesh)
                        cBuffer.Vertex4(pMesh->m_pCoords[nVertex * 3 + 0] * pCard->m_fMeshScale, 
                                        pMesh->m_pCoords[nVertex * 3 + 1] * pCard->m_fMeshScale, 
                                        pMesh->m_pCoords[nVertex * 3 + 2] * pCard->m_fMeshScale, fWindParam1);
                    }

                    // setup the triangle indices
                    for (int nIndex = 0; nIndex < pMesh->m_nNumIndices; ++nIndex)
                        cBuffer.AddIndex(c_nVertexTableStart + pMesh->m_pIndices[nIndex]);
                    m_sDrawData.m_pLeafMeshTriListLengths[nLod] += pMesh->m_nNumIndices;

                    if (pMesh->m_nNumIndices > 2 && pMesh->m_nNumVertices > 0)
                        m_bHasLeafMeshGeometry = true;
                }
            }
        }
    }

    m_nLeafTriCount = GetNumLeafTriangles( );
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeWrapper::ComputeCullRadius

void CSpeedTreeWrapper::ComputeCullRadius(void)
{
    // query dimensions
    float afBoundingBox[6];
    GetBoundingBox(afBoundingBox);

    // find tree's center since culling algorithm will use a spherical test
#ifdef SPEEDTREE_UPVECTOR_Y
    idv::Vec3 cCenter(0.0f, 0.5f * (afBoundingBox[1] + afBoundingBox[4]), 0.0f);
#else
    idv::Vec3 cCenter(0.0f, 0.0f, 0.5f * (afBoundingBox[2] + afBoundingBox[5]));
#endif

    // compare the distance from the center to the eight corners of the bounding
    // box and use the longest
    m_fHeightCullRadius = 0.0f;
    m_fSideCullRadius = 0.0f;
    for (int x = 0; x < 2; ++x)
    {
        for (int y = 0; y < 2; ++y)
        {
            for (int z = 0; z < 2; ++z)
            {
                // compute height cull radius
                idv::Vec3 cCorner(afBoundingBox[x * 3], afBoundingBox[y * 3 + 1], afBoundingBox[z * 3 + 2]);
                float fDistance = cCorner.DistanceSquared(cCenter);
                m_fHeightCullRadius = st_max(fDistance, m_fHeightCullRadius);

                // compute side cull radius
#ifdef SPEEDTREE_UPVECTOR_Y
                cCorner.Set(afBoundingBox[x * 3], cCenter[1], afBoundingBox[z * 3 + 2]);
#else
                cCorner.Set(afBoundingBox[x * 3], afBoundingBox[y * 3 + 1], cCenter[2]);
#endif
                fDistance = cCorner.DistanceSquared(cCenter);
                m_fSideCullRadius = st_max(fDistance, m_fSideCullRadius);
            }
        }
    }

    m_fHeightCullRadius = sqrt(m_fHeightCullRadius);
    m_fSideCullRadius = sqrt(m_fSideCullRadius);
}



