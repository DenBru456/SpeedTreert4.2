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

#include "SpeedTreeForest.h"
#include <cstdio>
#include "SpeedTreeWrapper.h"
#include <cfloat>
#include "IdvFilename.h"
#include "IdvRandom.h"
#include <algorithm>
#include "IdvState.h"
#include "IdvTimer.h"
#include "UpVector.h"
#include "IdvVectorMath.h"
#include "SpeedTreeTimeTracker.h"
#ifdef _XBOX
#include <omp.h>
#endif
#ifdef PS3
#include <sys/paths.h>
#endif
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Constants

#ifdef PS3
const char* c_pSpeedTreeShaderFilename = "SpeedTreeShaders.cgelf";
#else
const char* c_pSpeedTreeShaderFilename = "SpeedTree.fx";
#endif
const int c_nDiffuseLayer = 0;
const int c_nNormalMapLayer = 1;


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::CSpeedTreeForest

CSpeedTreeForest::CSpeedTreeForest( ) :
      m_fLightScale(1.0f)
    , m_fFogStart(300.0f)
    , m_fFogEnd(2000.0f)
    , m_bSelfShadowBound(false)
    , m_b360BillboardsSupported(false)
    , m_bAlphaTesting(true)
    , m_bWireframe(false)
    , m_bNormalMapping(true)
    , m_bVisible(true)
    , m_fGroundRepeat(0.025f)
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    , m_bAnyLocalSourcesActive(false)
#endif
    , m_fTime(0.0f)
{
    for (int nAxis = 0; nAxis < 3; ++nAxis)
    {
        m_afExtents[nAxis] = FLT_MAX;
        m_afExtents[nAxis + 3] = -FLT_MAX;
    }

    // default lighting
    m_afLightColor[0] = m_afLightColor[1] = m_afLightColor[2] = 1.0f;
    Assign3d(m_afLightColor, -0.707f, 0.0f, 0.707f);

    // fog color
    m_afFogColor[0] = m_afFogColor[1] = m_afFogColor[2] = 1.0f;

    for (int i = 0; i < 16; ++i)
        m_afLastModelviewMatrix[i] = 0.0f;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::~CSpeedTreeForest

CSpeedTreeForest::~CSpeedTreeForest( )
{
    for (int i = 0; i < int(m_vBaseTrees.size( )); ++i)
    {
        delete m_vBaseTrees[i];
        m_vBaseTrees[i] = NULL;
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::Draw

void CSpeedTreeForest::Draw(unsigned int uiFlagVector, bool bInitRenderStates)
{
    // initial render states & constants
    if (bInitRenderStates)
        InitRenderStates( );

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    m_bAnyLocalSourcesActive = m_cLocalWindEngine.AnySourcesAreActive( );
#endif

    CIdvState::SetAlphaTesting(m_bAlphaTesting && !m_bWireframe);
    CIdvState::SetRenderStyle(m_bWireframe ? CIdvState::WIREFRAME : CIdvState::SOLID);

    (void) m_conLightColor.Set3fv(m_afLightColor);
    (void) m_conLightColor_PS.Set3fv(m_afLightColor);
    (void) m_conLightDir.Set3fv(m_afLightDir);
    (void) m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix( );
    (void) m_conFogColor.Set3fv(m_afFogColor);
    (void) m_conFogParams.Set3f(m_fFogStart, m_fFogEnd, m_fFogEnd - m_fFogStart);

#ifdef SPEEDTREE_WORLD_TRANSLATE
    float afCameraPos[3];
    float afCameraDir[3];
    CSpeedTreeRT::GetCamera(afCameraPos, afCameraDir);
    (void) m_conCameraPos.Set3fv(afCameraPos);
#endif

    // branches
    CIdvState::SetFaceCulling(CIdvState::BACK);
    if (uiFlagVector & BRANCHES)
    {
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_conSelfShadowMap.SetTexture(m_texSelfShadow, 2);
        m_bSelfShadowBound = true;
#endif

        DrawBranches( );
    }

    // set composite texture
    (void) m_conDiffuseCompositeLeafMap.SetTexture(m_texLeavesAndFronds[CSpeedTreeRT::TL_DIFFUSE], 0);
    if (m_bNormalMapping)
        (void) m_conNormalCompositeLeafMap.SetTexture(m_texLeavesAndFronds[CSpeedTreeRT::TL_NORMAL], 1);
    else
        (void) m_conNormalCompositeLeafMap.SetTexture(m_texFlatNormalMap, 1);

    // leaves 
    CIdvState::SetFaceCulling(CIdvState::NONE);

    if (uiFlagVector & LEAVES)
    {
        DrawLeafCards( );
        DrawLeafMeshes( );
    }

    // fronds
    if (uiFlagVector & FRONDS)
    {
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_conSelfShadowMap.SetTexture(m_texSelfShadow, 2);
        m_bSelfShadowBound = true;
#endif

        DrawFronds( );
    }

    CIdvTexture::Disable(1);

    // billboards
    if (uiFlagVector & BILLBOARDS)
    {
        (void) m_conBillboardDiffuseMap.SetTexture(m_texBillboards[CSpeedTreeRT::TL_DIFFUSE], 0);
        if (m_bNormalMapping)
            (void) m_conBillboardNormalMap.SetTexture(m_texBillboards[CSpeedTreeRT::TL_NORMAL], 1);
        else
            (void) m_conBillboardNormalMap.SetTexture(m_texFlatNormalMap, 1);

        UploadLightAdjustment( );
        if (!m_v360TexCoordTable.empty( ))
        {
            st_assert(int(m_v360TexCoordTable.size( )) % 4 == 0);
            (void) m_con360TexCoords.SetArray4f(&m_v360TexCoordTable[0], int(m_v360TexCoordTable.size( )) / 4);
        }

        DrawVertBillboards(0);
        if (m_b360BillboardsSupported)
            DrawVertBillboards(1);

#ifdef SPEEDTREE_HORZ_BILLBOARDS
        DrawHorzBillboards( );
#endif
    }

    // debug draws
    //m_cCullEngine.DrawActiveCells( );
    //DrawCullRadii( );
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PreCacheLocalSpeedWindProfiles

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS

void CSpeedTreeForest::PreCacheLocalSpeedWindProfiles(const st_vector_string& vSourceFilenames)
{
    for (int i = 0; i < int(vSourceFilenames.size( )); ++i)
    {
        CLocalWindSource cSource;

        cSource.SetConfigFile(vSourceFilenames[i]);
        m_cLocalWindEngine.LoadLocalConfig(&cSource);
    }
}

#endif


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::SetGlobalWind

void CSpeedTreeForest::SetGlobalWind(const float afDir[3], float fStrength)
{
    for (int i = 0; i < int(m_vBaseTrees.size( )); ++i)
        m_vBaseTrees[i]->GetGeneralWind( )->SetWindStrengthAndDirection(fStrength, afDir[0], afDir[1], afDir[2]);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PopulateFromStfFile

bool CSpeedTreeForest::PopulateFromStfFile(const char* pFilename)
{
    bool bSuccess = false;

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Loading STF file '" + IdvNoPath(pFilename) + "'");
#endif

    CSpeedTreeStfParser cParser;
    if (cParser.Parse(pFilename))
    {
        bSuccess = PopulateManually(cParser.GetTreeTypes( ), cParser.GetTreeInstances( ));
    }

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Loading STF file '" + IdvNoPath(pFilename) + "'");
#endif

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PopulateRandomly

bool CSpeedTreeForest::PopulateRandomly(const float afExtents[6], const st_vector_string& vSptFiles, int nNumInstances, float fRandomScaleMin, float fRandomScaleMax)
{
    bool bSuccess = false;

    if (!vSptFiles.empty( ) && nNumInstances > 0)
    {
#ifdef SPEEDTREE_TRACK_TIME
        CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Random population");
#endif

        // copy filenames into base parameters vector
        int nNumBaseTrees = int(vSptFiles.size( ));
        st_vector_treetype vBaseTrees(nNumBaseTrees);
        int i = 0;
        for (i = 0; i < nNumBaseTrees; ++i)
            vBaseTrees[i].m_strSptFilename = vSptFiles[i];

        // build an array of instance parameters
        st_vector_vector_treeinstance vInstances(nNumInstances);
        for (i = 0; i < nNumInstances; ++i)
        {
            SSpeedTreeInstance sInstance;

            sInstance.m_nBaseIndex = IdvRandom(0, int(vSptFiles.size( ) - 1));
            // trees are placed on flat plane, but don't have to be
#ifdef SPEEDTREE_UPVECTOR_Y
            sInstance.m_afPos[0] = IdvRandom(afExtents[0], afExtents[3]);
            sInstance.m_afPos[1] = 0.0f;
            sInstance.m_afPos[2] = IdvRandom(afExtents[2], afExtents[5]);
#else
            sInstance.m_afPos[0] = IdvRandom(afExtents[0], afExtents[3]);
            sInstance.m_afPos[1] = IdvRandom(afExtents[1], afExtents[4]);
            sInstance.m_afPos[2] = 0.0f;
#endif

            sInstance.m_fRotation = IdvRandom(0.0f, idv::Pi * 2.0f);
            sInstance.m_fScale = IdvRandom(fRandomScaleMin, fRandomScaleMax);

            vInstances[sInstance.m_nBaseIndex].push_back(sInstance);
        }

#ifdef SPEEDTREE_TRACK_TIME
        CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Random population");
#endif

        // populate
        bSuccess = PopulateManually(vBaseTrees, vInstances);
    }

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::AdjustExtents

void CSpeedTreeForest::AdjustExtents(float x, float y, float z)
{
    // min
    m_afExtents[0] = st_min(m_afExtents[0], x);
    m_afExtents[1] = st_min(m_afExtents[1], y); 
    m_afExtents[2] = st_min(m_afExtents[2], z); 

    // max
    m_afExtents[3] = st_max(m_afExtents[3], x); 
    m_afExtents[4] = st_max(m_afExtents[4], y); 
    m_afExtents[5] = st_max(m_afExtents[5], z);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PopulateManually

bool CSpeedTreeForest::PopulateManually(const st_vector_treetype& vBaseTrees, const st_vector_vector_treeinstance& vInstances, const idv::Region& cExtents)
{
    bool bSuccess = false;

    // setup
    const int nNumBaseTrees = int(vBaseTrees.size( ));
    const SSpeedTreeType* pBaseTrees = &vBaseTrees[0];

    // guess at paths
    const st_string strSptPath = (nNumBaseTrees > 0 && !pBaseTrees) ? "" : IdvPath(pBaseTrees[0].m_strSptFilename);

    // create and load the base trees
    int i = 0;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        // make a new tree structure.  SpeedTree's placement new operator isn't used since 
        // CSpeedTreeRT::new is overridden to use it automatically
        CSpeedTreeWrapper* pBaseTree = new CSpeedTreeWrapper;

        // load this base tree that its instances will reference
        st_string strError = pBaseTree->LoadSptFile(pBaseTrees[i].m_strSptFilename.c_str( ), 
                                                    pBaseTrees[i].m_nSeed,
                                                    pBaseTrees[i].m_fSize,
                                                    pBaseTrees[i].m_fSizeVariance);
        if (strError.empty( ))
            AddBaseTree(pBaseTree);
        else
            IdvError("SPT load failure - %s", strError.c_str( ));
    }

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Populating forest");
#endif

    // setup the instances (each instance is a unique placement of one of the base trees)
    int nTotalNumInstances = 0;
    if (!m_vBaseTrees.empty( ))
    {
        int nBase = 0;
        for (nBase = 0; nBase < nNumBaseTrees; ++nBase)
            nTotalNumInstances += int(vInstances[nBase].size( ));

        if (nTotalNumInstances < 1)
        {
            IdvError("One of the sub-forest objects has no trees\n");
            return false;
        }

        m_vAllTrees.resize(nTotalNumInstances);
        int nInstanceCounter = 0;
        for (nBase = 0; nBase < nNumBaseTrees; ++nBase)
        {
            // setup
            st_assert(nBase < int(vInstances.size( )));
            const st_vector_treeinstance& vInstanceSet = vInstances[nBase];
            const int nNumInstances = int(vInstanceSet.size( ));
            CSpeedTreeWrapper* pBaseTree = m_vBaseTrees[nBase];

            for (int i = 0; i < nNumInstances; ++i)
            {
                const SSpeedTreeInstance* pInstanceDesc = &vInstanceSet[i];
                CSpeedTreeInstance* pInstance = &m_vAllTrees[nInstanceCounter++];

                // define the instance
                pBaseTree->MakeInstance(pInstance);
                pInstance->SetScale(pInstanceDesc->m_fScale);
                pInstance->SetPos(pInstanceDesc->m_afPos);
                pInstance->SetRotation(pInstanceDesc->m_fRotation);
                pInstance->SetWindMatrixOffset(IdvRandom(0.0f, 1000.0f));
                AddInstance(pInstance);
            }
        }

#ifdef SPEEDTREE_TRACK_TIME
        CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Populating forest");
#endif

        // only proceed if we successfully created the trees
        if (int(m_vAllTrees.size( )) == nTotalNumInstances)
        {
            // load textures, shaders, init vertex buffers, etc.
            if (InitGraphics(strSptPath))
            {
#ifdef SPEEDTREE_TRACK_TIME
                CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Initializing cull engine");
#endif
                // setup grid-based frustum culling
                if (m_cCullEngine.Init(&m_vAllTrees[0], int(m_vAllTrees.size( )), int(m_vBaseTrees.size( )), 50, 50, cExtents))
                {
                    bSuccess = true;
                }
#ifdef SPEEDTREE_TRACK_TIME
                CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Initializing cull engine");
#endif
            }
        }
    }
    else
        IdvError("No SPT files loaded");

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSortByBase

class CSortByBase
{
public:
    bool operator( )(const CSpeedTreeInstance& cLeft, const CSpeedTreeInstance& cRight)
    {
        return (cLeft.InstanceOf( )->SortIndex( ) < cRight.InstanceOf( )->SortIndex( ));
    }
};


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::InitRenderStates

void CSpeedTreeForest::InitRenderStates(void)
{
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    for (int nLayer = 0; nLayer < 4; ++nLayer)
    {
        CIdvState::Device( )->SetSamplerState(nLayer, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        CIdvState::Device( )->SetSamplerState(nLayer, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    }
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::InitGraphics
//
//  This function initializes most of the graphics constructs needed
//  for forest rendering.  Called after the forest has been populated.

bool CSpeedTreeForest::InitGraphics(const st_string& strResourcePath)
{
    bool bSuccess = false;

    // setup geometry
    int nNumBaseTrees = int(m_vBaseTrees.size( ));

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Setting up vertex & index buffers");
#endif

    // branches
    bool bGeometryPresent = false;
    int i = 0;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        m_vBaseTrees[i]->SetupBranchGeometry(m_cBranchGeometry);
        if (m_vBaseTrees[i]->HasBranchGeometry( ))
            bGeometryPresent = true;
        m_vBaseTrees[i]->DeleteBranchGeometry( );
    }
    if (bGeometryPresent)
    {
        m_cBranchGeometry.FinishVertices( );
        m_cBranchGeometry.FinishIndices( );
    }

    // fronds
    bGeometryPresent = false;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        m_vBaseTrees[i]->SetupFrondGeometry(m_cFrondGeometry);
        if (m_vBaseTrees[i]->HasFrondGeometry( ))
            bGeometryPresent = true;
        m_vBaseTrees[i]->DeleteFrondGeometry( );
    }
    if (bGeometryPresent)
    {
        m_cFrondGeometry.FinishVertices( );
        m_cFrondGeometry.FinishIndices( );
    }

    // leaf cards
    bGeometryPresent = false;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        m_vBaseTrees[i]->SetupLeafCardGeometry(m_cLeafCardGeometry);
        if (m_vBaseTrees[i]->HasLeafCardGeometry( ))
            bGeometryPresent = true;
    }
    if (bGeometryPresent)
        m_cLeafCardGeometry.FinishVertices( );

    // leaf meshes
    bGeometryPresent = false;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        m_vBaseTrees[i]->SetupLeafMeshGeometry(m_cLeafMeshGeometry);
        if (m_vBaseTrees[i]->HasLeafMeshGeometry( ))
            bGeometryPresent = true;
        m_vBaseTrees[i]->DeleteLeafGeometry( );
    }
    if (bGeometryPresent)
    {
        m_cLeafMeshGeometry.FinishVertices( );
        m_cLeafMeshGeometry.FinishIndices( );
    }

    // billboards
    int nTexCoordsOffset = 0;
    for (i = 0; i < nNumBaseTrees; ++i)
    {
        m_vBaseTrees[i]->SetupBillboardGeometry(nTexCoordsOffset);
        nTexCoordsOffset += m_vBaseTrees[i]->GetDrawData( ).m_nNum360Billboards;
    }

    // flush the rest of the transient RT data 
    for (i = 0; i < nNumBaseTrees; ++i)
        m_vBaseTrees[i]->DeleteTransientData( );

    // build 360-degree billboard texcoords table
    BuildBillboardTexcoordsTable( );

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Setting up vertex & index buffers");
#endif

    // textures
    LoadTextures(strResourcePath);

    // shaders
    if (LoadShaders( ))
        bSuccess = true;

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::SetFogParams

void CSpeedTreeForest::SetFogParams(float fStart, float fEnd, const float afColor[3])
{
    st_assert(afColor);

    m_fFogStart = fStart;
    m_fFogEnd = fEnd;
    memcpy(m_afFogColor, afColor, 3 * sizeof(float));
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::SetProjection

void CSpeedTreeForest::SetProjection(float fAspectRatio, float fFieldOfView, float fFarClip)
{
    m_cCullEngine.SetProjection(fAspectRatio, fFieldOfView, fFarClip);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::UpdateCamera

void CSpeedTreeForest::UpdateCamera(const float afCameraPos[3], const float afProjectionMatrix[16], const float afModelviewMatrix[16], bool bOverride)
{
    bool bCameraOrientationChanged = memcmp(m_afLastModelviewMatrix, afModelviewMatrix, 16 * sizeof(float)) != 0 ||
                                     memcmp(m_afLastProjectionMatrix, afProjectionMatrix, 16 * sizeof(float)) != 0 ||
                                     memcmp(m_afLastCameraPos, afCameraPos, 3 * sizeof(float));

    memcpy(m_afLastModelviewMatrix, afModelviewMatrix, 16 * sizeof(float));
    memcpy(m_afLastProjectionMatrix, afProjectionMatrix, 16 * sizeof(float));
    memcpy(m_afLastCameraPos, afCameraPos, 3 * sizeof(float));

    // this is a static call, so it will affect all of the shader's modelview/projection matrices
    CIdvConstant::UpdateModelviewProjectionMatrix(afProjectionMatrix, afModelviewMatrix);

    // run through the trees, updating the cull status for each
    if (bCameraOrientationChanged || bOverride)
    {
        m_cCullEngine.SetCamera(afCameraPos, afProjectionMatrix, afModelviewMatrix);
        m_cCullEngine.Cull( );

        // pass new camera information into SpeedTreeRT
        float afCameraDir[3] = { afModelviewMatrix[2], afModelviewMatrix[6], afModelviewMatrix[10] };
        CSpeedTreeRT::SetCamera(afCameraPos, afCameraDir);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::ForceCameraUpdate

void CSpeedTreeForest::ForceCameraUpdate(void)
{
    float afCameraPos[3], afCameraDir[3];
    CSpeedTreeRT::GetCamera(afCameraPos, afCameraDir);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::GetFrustumExtents

void CSpeedTreeForest::GetFrustumExtents(float afExtents[6])
{
    m_cCullEngine.GetFrustumExtents(afExtents + 0, afExtents + 3);
}


#ifdef SPEEDTREE_SELF_SHADOW_LAYER

///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::AdjustSelfShadow
//
//  Returns true if a bind takes place

bool CSpeedTreeForest::AdjustSelfShadow(bool bGeometryReceivesShadow)
{
    bool bBind = false;

    if (bGeometryReceivesShadow && !m_bSelfShadowBound)
    {
        (void) m_conSelfShadowMap.SetTexture(m_texSelfShadow, 2);
        m_bSelfShadowBound = true;
        bBind = true;
    }
    else if (!bGeometryReceivesShadow && m_bSelfShadowBound)
    {
        (void) m_conSelfShadowMap.SetTexture(m_texWhite, 2);
        m_bSelfShadowBound = false;
        bBind = true;
    }

    return bBind;
}

#endif


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawBranches

void CSpeedTreeForest::DrawBranches(void)
{
    bool bContextBound = false;

    // bind the branch vertex buffer
    if (!m_cBranchGeometry.Empty( ))
    {
        int nNumBaseTrees = int(m_vBaseTrees.size( ));
        for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
        {
            const CSpeedTreeWrapper* pBaseTree = m_vBaseTrees[nBaseIndex];
            st_assert(pBaseTree);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
            // if no sources are active, upload the global wind matrices upfront since they're shared 
            // by the whole forest; if sources are active, unique matrices will be uploaded per instance
            if (!m_bAnyLocalSourcesActive)
                pBaseTree->UploadWindMatrices(m_conWindMatrices);
#else
            // if not using local effects, just upload the SpeedWind values for this base tree
            pBaseTree->UploadWindMatrices(m_conWindMatrices);
#endif

            if (pBaseTree->HasBranchGeometry( ) &&
                m_cCullEngine.First3dTree(nBaseIndex))
            {
                if (!bContextBound)
                {
                    m_sDrawStats.m_nBufferBinds++;
                    (void) m_cBranchTechnique.Begin( );
                    (void) m_cBranchGeometry.BindVertexBuffer(true);
                    (void) m_cBranchGeometry.BindIndexBuffer( );

                    bContextBound = true;
                }

                const CSpeedTreeWrapper::SDrawData* pDrawData = &pBaseTree->GetDrawData( );

                // upload textures
                (void) m_conBranchDiffuseMap.SetTexture(pBaseTree->GetBranchMap(CSpeedTreeRT::TL_DIFFUSE), 0);
                if (m_bNormalMapping)
                    (void) m_conBranchNormalMap.SetTexture(pBaseTree->GetBranchMap(CSpeedTreeRT::TL_NORMAL), 1);
                else
                    (void) m_conBranchNormalMap.SetTexture(m_texFlatNormalMap, 1);
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
                // not every tree will have a detail layer, so check that we have a valid one before binding
                const CIdvTexture& cDetailMap = pBaseTree->GetBranchMap(CSpeedTreeRT::TL_DETAIL);
                if (cDetailMap.IsValid( ))
                    (void) m_conBranchDetailMap.SetTexture(cDetailMap, 3);
                else
                    (void) m_conBranchDetailMap.SetTexture(m_texNoDetail, 3);
#endif

                // upload material
                (void) m_conAmbientMaterial.Set3fv(pBaseTree->GetBranchMaterial( ).Ambient( ));
                (void) m_conDiffuseMaterial.Set3fv(pBaseTree->GetBranchMaterial( ).Diffuse( ));
                (void) m_conDiffuseScale.Set1f(pBaseTree->GetLightScales( ).m_fBranchLightScalar * pBaseTree->GetLightScales( ).m_fGlobalLightScalar * m_fLightScale);

#ifdef SPEEDTREE_SELF_SHADOW_LAYER
                (void) AdjustSelfShadow(pBaseTree->BranchesReceiveShadows( ));
#endif

#if defined(SPEEDTREE_OPENGL) && !defined(PS3)
                // Cg for Windows requires this in order for a texture bind to take effect.  
                (void) m_cBranchTechnique.Begin( );
#endif

                // render instances of this base
                int nBranchLevel = 0;
                float fBranchAlpha = 0.0f;
                const CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBaseIndex);
                while (pTree)
                {
                    pTree->GetBranchLod(nBranchLevel, fBranchAlpha);
                    st_assert(nBranchLevel > -1);

                    CIdvState::SetAlphaFunction(CIdvState::GREATER, fBranchAlpha);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
                    if (m_bAnyLocalSourcesActive)
                    {
                        pBaseTree->UploadWindMatrices(m_conWindMatrices, pTree);
                        if (pTree->GetLocalWind( ))
                            ++m_sDrawStats.m_nNumLocallyComputedTrees;
                    }
#endif

                    (void) m_conTreePos.Set3fvPlus1f(pTree->Pos( ), pTree->Scale( ));
                    (void) m_conTreeRotationTrig.Set4fv(pTree->RotationTrigValues( ));
                    (void) m_conWindMatrixOffset.Set1f(pTree->WindMatrixOffset( ));
#ifdef SPEEDTREE_BRANCH_FADING
                    (void) m_conBranchLodValues.Set2f(pTree->GetLod( ), pBaseTree->BranchFadeDistance( ));
#endif

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
                    (void) m_cBranchTechnique.CommitChanges( );
#endif

                    (void) m_cBranchGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLE_STRIP,
                                                         pDrawData->m_pBranchIndexDataStart[nBranchLevel], 
                                                         pDrawData->m_pBranchStripLengths[nBranchLevel]);
                    ++m_sDrawStats.m_nNumDrawCalls;
                    m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pBranchStripLengths[nBranchLevel] - 2;
                    ++m_sDrawStats.m_nNum3DTrees;

                    pTree = m_cCullEngine.Next3dTree( );
                }
            }
        }

        if (bContextBound)
        {
            CIdvGeometryBuffer::UnBindVertexBuffer(true);
            CIdvGeometryBuffer::UnBindIndexBuffer( );

            (void) m_cBranchTechnique.End( );
            m_sDrawStats.m_nBufferBinds++;
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawFronds

void CSpeedTreeForest::DrawFronds(void)
{
    bool bContextBound = false;

    if (!m_cFrondGeometry.Empty( ))
    {
        int nNumBaseTrees = int(m_vBaseTrees.size( ));
        for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
        {
            const CSpeedTreeWrapper* pBaseTree = m_vBaseTrees[nBaseIndex];
            st_assert(pBaseTree);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
            // if no sources are active, upload the global wind matrices upfront since they're shared 
            // by the whole forest; if sources are active, unique matrices will be uploaded per instance
            if (!m_bAnyLocalSourcesActive)
                pBaseTree->UploadWindMatrices(m_conWindMatrices);
#else
            // if not using local effects, just upload the SpeedWind values for this base tree
            pBaseTree->UploadWindMatrices(m_conWindMatrices);
#endif

            if (pBaseTree->HasFrondGeometry( ) &&
                m_cCullEngine.First3dTree(nBaseIndex))
            {
                if (!bContextBound)
                {
                    m_sDrawStats.m_nBufferBinds++;
                    (void) m_cFrondTechnique.Begin( );
                    (void) m_cFrondGeometry.BindVertexBuffer(true);
                    (void) m_cFrondGeometry.BindIndexBuffer( );

                    bContextBound = true;
                }

                const CSpeedTreeWrapper::SDrawData* pDrawData = &pBaseTree->GetDrawData( );

                // upload material
                (void) m_conAmbientMaterial.Set3fv(pBaseTree->GetFrondMaterial( ).Ambient( ));
                (void) m_conDiffuseMaterial.Set3fv(pBaseTree->GetFrondMaterial( ).Diffuse( ));
                (void) m_conDiffuseScale.Set1f(pBaseTree->GetLightScales( ).m_fFrondLightScalar * pBaseTree->GetLightScales( ).m_fGlobalLightScalar * m_fLightScale);

#ifdef SPEEDTREE_SELF_SHADOW_LAYER
                if (AdjustSelfShadow(pBaseTree->FrondsReceiveShadows( )))
                {
#if defined(SPEEDTREE_OPENGL) && !defined(PS3)
                    // Cg for Windows requires this in order for a texture bind to take effect.
                    (void) m_cFrondTechnique.Begin( );
#endif
                }
#endif

                // render instances of this base
                int nFrondLevel = 0;
                float fFrondAlpha = 0.0f;
                CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBaseIndex);

                while (pTree)
                {
                    pTree->GetFrondLod(nFrondLevel, fFrondAlpha);
                    st_assert(nFrondLevel > -1);

                    CIdvState::SetAlphaFunction(CIdvState::GREATER, fFrondAlpha);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
                    if (m_bAnyLocalSourcesActive)
                        pBaseTree->UploadWindMatrices(m_conWindMatrices, pTree);
#endif

                    (void) m_conTreePos.Set3fvPlus1f(pTree->Pos( ), pTree->Scale( ));
                    (void) m_conTreeRotationTrig.Set4fv(pTree->RotationTrigValues( ));
                    (void) m_conWindMatrixOffset.Set1f(pTree->WindMatrixOffset( ));
#ifdef SPEEDTREE_BRANCH_FADING
                    (void) m_conBranchLodValues.Set2f(pTree->GetLod( ), pBaseTree->FrondFadeDistance( ));
#endif
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
                    (void) m_cFrondTechnique.CommitChanges( );
#endif

                    (void) m_cFrondGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLE_STRIP, 
                                                        pDrawData->m_pFrondIndexDataStart[nFrondLevel], 
                                                        pDrawData->m_pFrondStripLengths[nFrondLevel]);
                    m_sDrawStats.m_nNumDrawCalls++;
                    m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pFrondStripLengths[nFrondLevel] - 2;

                    pTree = m_cCullEngine.Next3dTree( );
                }
            }
        }

        if (bContextBound)
        {
            CIdvGeometryBuffer::UnBindVertexBuffer(true);
            CIdvGeometryBuffer::UnBindIndexBuffer( );

            (void) m_cFrondTechnique.End( );
            m_sDrawStats.m_nBufferBinds++;
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawLeafCards

void CSpeedTreeForest::DrawLeafCards(void)
{
    bool bContextBound = false;

    if (m_cLeafCardGeometry.NumVertices( ) > 0)
    {
        CIdvGeometryBuffer::UnBindIndexBuffer( );

        int nNumBaseTrees = int(m_vBaseTrees.size( ));
        for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
        {
            const CSpeedTreeWrapper* pBaseTree = m_vBaseTrees[nBaseIndex];
            st_assert(pBaseTree);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
            // if no sources are active, upload the global wind matrices and angles upfront since they're shared 
            // by the whole forest; if sources are active, unique matrices will be uploaded per instance
            if (!m_bAnyLocalSourcesActive)
            {
                pBaseTree->UploadWindMatrices(m_conWindMatrices);
                pBaseTree->UploadLeafWindAngles(m_conLeafCardAngles);
            }
#else
            // if not using local effects, just upload the SpeedWind values for this base tree
            pBaseTree->UploadWindMatrices(m_conWindMatrices);
            pBaseTree->UploadLeafWindAngles(m_conLeafCardAngles);
#endif

            if (pBaseTree->HasLeafCardGeometry( ) &&
                m_cCullEngine.First3dTree(nBaseIndex))
            {
                if (!bContextBound)
                {
                    m_sDrawStats.m_nBufferBinds++;
                    (void) m_cLeafCardTechnique.Begin( );
                    (void) m_cLeafCardGeometry.BindVertexBuffer(true);
                    UploadBillboardData(true);
                    bContextBound = true;
                }
                const CSpeedTreeWrapper::SDrawData* pDrawData = &pBaseTree->GetDrawData( );

                // upload material
                (void) m_conAmbientScale.Set1f(pBaseTree->GetLightScales( ).m_fAmbientScalar);
                (void) m_conAmbientMaterial.Set3fv(pBaseTree->GetLeafMaterial( ).Ambient( ));
                (void) m_conDiffuseMaterial.Set3fv(pBaseTree->GetLeafMaterial( ).Diffuse( ));
                (void) m_conDiffuseScale.Set1f(pBaseTree->GetLightScales( ).m_fLeafLightScalar * pBaseTree->GetLightScales( ).m_fGlobalLightScalar * m_fLightScale);
                (void) m_conLeafLightingAdjust.Set1f(pBaseTree->GetLeafLightingAdjustment( ));

                // upload leaf wind scalars
                (void) m_conLeafCardAngleScalars.Set2f(pBaseTree->GetLeafRockScalar( ), pBaseTree->GetLeafRustleScalar( ));

                // render instances of this base
                int anLeafLevels[2];
                float afLeafAlphas[2];
                CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBaseIndex);
                while (pTree)
                {
                    pTree->GetLeafLod(anLeafLevels, afLeafAlphas);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
                    if (m_bAnyLocalSourcesActive)
                    {
                        pBaseTree->UploadWindMatrices(m_conWindMatrices, pTree);
                        pBaseTree->UploadLeafWindAngles(m_conLeafCardAngles, pTree);
                    }
#endif

                    (void) m_conTreePos.Set3fvPlus1f(pTree->Pos( ), pTree->Scale( ));
                    (void) m_conWindMatrixOffset.Set1f(pTree->WindMatrixOffset( ));
                    (void) m_conTreeRotationTrig.Set4fv(pTree->RotationTrigValues( ));
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
                    (void) m_cLeafCardTechnique.CommitChanges( );
#endif

                    // leaves 0
                    if (anLeafLevels[0] > -1)
                    {
                        CIdvState::SetAlphaFunction(CIdvState::GREATER, afLeafAlphas[0]);

#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
                        (void) m_cLeafCardGeometry.DrawArrays(CIdvGeometryBuffer::QUADS, pDrawData->m_pLeafCardVertexDataStart[anLeafLevels[0]], pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[0]]);
#elif SPEEDTREE_DIRECTX9
                        (void) m_cLeafCardGeometry.DrawArrays(CIdvGeometryBuffer::TRIANGLES, pDrawData->m_pLeafCardVertexDataStart[anLeafLevels[0]], pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[0]]);
#endif
                        m_sDrawStats.m_nNumDrawCalls++;
                        m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[0]] / 2;
                    }

                    // leaves 1
                    if (anLeafLevels[1] > -1)
                    {
                        CIdvState::SetAlphaFunction(CIdvState::GREATER, afLeafAlphas[1]);

#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
                        (void) m_cLeafCardGeometry.DrawArrays(CIdvGeometryBuffer::QUADS, pDrawData->m_pLeafCardVertexDataStart[anLeafLevels[1]], pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[1]]);
#elif SPEEDTREE_DIRECTX9
                        (void) m_cLeafCardGeometry.DrawArrays(CIdvGeometryBuffer::TRIANGLES, pDrawData->m_pLeafCardVertexDataStart[anLeafLevels[1]], pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[1]]);
#endif
                        m_sDrawStats.m_nNumDrawCalls++;
                        m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pLeafCardVertexDataLengths[anLeafLevels[1]] / 2;
                    }

                    pTree = m_cCullEngine.Next3dTree( );
                }
            }
        }

        if (bContextBound)
        {
            m_cLeafCardGeometry.UnBindVertexBuffer(true);
            (void) m_cLeafCardTechnique.End( );
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawLeafMeshes

void CSpeedTreeForest::DrawLeafMeshes(void)
{
    bool bContextBound = false;

    if (m_cLeafMeshGeometry.NumVertices( ) > 0)
    {
        // render leaf meshes
        int nNumBaseTrees = int(m_vBaseTrees.size( ));
        for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
        {
            const CSpeedTreeWrapper* pBaseTree = m_vBaseTrees[nBaseIndex];
            st_assert(pBaseTree);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
            // if no sources are active, upload the global wind matrices and angles upfront since they're shared 
            // by the whole forest; if sources are active, unique matrices will be uploaded per instance
            if (!m_bAnyLocalSourcesActive)
            {
                pBaseTree->UploadWindMatrices(m_conWindMatrices);
                pBaseTree->UploadLeafWindAngles(m_conLeafMeshAngles);
            }
#else
            // if not using local effects, just upload the SpeedWind values for this base tree
            pBaseTree->UploadWindMatrices(m_conWindMatrices);
            pBaseTree->UploadLeafWindAngles(m_conLeafMeshAngles);
#endif

            if (pBaseTree->HasLeafMeshGeometry( ) &&
                m_cCullEngine.First3dTree(nBaseIndex))
            {
                if (!bContextBound)
                {
                    m_sDrawStats.m_nBufferBinds++;
                    (void) m_cLeafMeshTechnique.Begin( );
                    (void) m_cLeafMeshGeometry.BindVertexBuffer(true);
                    (void) m_cLeafMeshGeometry.BindIndexBuffer( );
                    bContextBound = true;
                }

                const CSpeedTreeWrapper::SDrawData* pDrawData = &pBaseTree->GetDrawData( );

                // upload material
                (void) m_conAmbientScale.Set1f(pBaseTree->GetLightScales( ).m_fAmbientScalar);
                (void) m_conAmbientMaterial.Set3fv(pBaseTree->GetLeafMaterial( ).Ambient( ));
                (void) m_conDiffuseMaterial.Set3fv(pBaseTree->GetLeafMaterial( ).Diffuse( ));
                (void) m_conDiffuseScale.Set1f(pBaseTree->GetLightScales( ).m_fLeafLightScalar * pBaseTree->GetLightScales( ).m_fGlobalLightScalar * m_fLightScale);
                (void) m_conLeafLightingAdjust.Set1f(pBaseTree->GetLeafLightingAdjustment( ));

                // upload leaf wind scalars
                (void) m_conLeafMeshAngleScalars.Set2f(pBaseTree->GetLeafRockScalar( ), pBaseTree->GetLeafRustleScalar( ));

                // render instances of this base
                int anLeafLevels[2];
                float afLeafAlphas[2];
                CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBaseIndex);
                while (pTree)
                {
                    pTree->GetLeafLod(anLeafLevels, afLeafAlphas);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
                    if (m_bAnyLocalSourcesActive)
                    {
                        pBaseTree->UploadWindMatrices(m_conWindMatrices, pTree);
                        pBaseTree->UploadLeafWindAngles(m_conLeafMeshAngles, pTree);
                    }
#endif

                    (void) m_conTreePos.Set3fvPlus1f(pTree->Pos( ), pTree->Scale( ));
                    (void) m_conWindMatrixOffset.Set1f(pTree->WindMatrixOffset( ));
                    (void) m_conTreeRotationTrig.Set4fv(pTree->RotationTrigValues( ));
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
                    (void) m_cLeafMeshTechnique.CommitChanges( );
#endif

                    // leaves 0
                    if (anLeafLevels[0] > -1)
                    {
                        CIdvState::SetAlphaFunction(CIdvState::GREATER, afLeafAlphas[0]);

                        (void) m_cLeafMeshGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLES, 
                                                               pDrawData->m_pLeafMeshIndexDataStart[anLeafLevels[0]], 
                                                               pDrawData->m_pLeafMeshTriListLengths[anLeafLevels[0]]);
                        m_sDrawStats.m_nNumDrawCalls++;
                        m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pLeafMeshTriListLengths[anLeafLevels[0]] / 2;
                    }

                    // leaves 1
                    if (anLeafLevels[1] > -1)
                    {
                        CIdvState::SetAlphaFunction(CIdvState::GREATER, afLeafAlphas[1]);

                        (void) m_cLeafMeshGeometry.DrawIndexed(CIdvGeometryBuffer::TRIANGLES, 
                                                               pDrawData->m_pLeafMeshIndexDataStart[anLeafLevels[1]], 
                                                               pDrawData->m_pLeafMeshTriListLengths[anLeafLevels[1]]);
                        m_sDrawStats.m_nNumDrawCalls++;
                        m_sDrawStats.m_nNumTrianglesDrawn += pDrawData->m_pLeafMeshTriListLengths[anLeafLevels[1]] / 2;
                    }

                    pTree = m_cCullEngine.Next3dTree( );
                }
            }
        }

        if (bContextBound)
        {
            m_cLeafMeshGeometry.UnBindVertexBuffer(true);
            m_cLeafMeshGeometry.UnBindIndexBuffer( );
            (void) m_cLeafMeshTechnique.End( );
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawVertBillboards

void CSpeedTreeForest::DrawVertBillboards(int nPass)
{
#if defined(SPEEDTREE_HORZ_BILLBOARDS) && defined(SPEEDTREE_FADE_VERT_WITH_HORZ_BILLBOARDS)
    const float c_fHorzFadeValue = CSpeedTreeRT::GetHorzBillboardFadeValue( );
    if (c_fHorzFadeValue == 1.0f)
        return;
#endif

    CSpeedTreeCullEngine::SVisibleBB sBBs;
    const CIdvInterleavedBuffer* pBuffer = m_cCullEngine.FirstBillboardCell(sBBs);

    if (pBuffer)
    {
        // setup a few constants for leaf billboarding
        UploadBillboardData(false, nPass);

        // bind the technique
        (void) m_cBillboardTechniques[nPass].Begin( );

        // setup static alpha test value
        CIdvState::SetAlphaFunction(CIdvState::GREATER, 84.0f);

#if defined(SPEEDTREE_HORZ_BILLBOARDS) && defined(SPEEDTREE_FADE_VERT_WITH_HORZ_BILLBOARDS)
        m_conHorzBillboardFadeValue.Set1f(1.0f - c_fHorzFadeValue);
#endif

        (void) m_cBillboardTechniques[nPass].CommitChanges( );

        // render billboards, cell by cell
        const CIdvInterleavedBuffer* pFirstBuffer = NULL;
        while (pBuffer)
        {
            // draw billboards
            if (sBBs.m_nNumVertBBs > 0)
            {
                if (!pFirstBuffer)
                {
                    pFirstBuffer = pBuffer;
                    // all billboard objects shared the same vertex format, so only enable it once
                    pFirstBuffer->EnableFormat( );
                }

                // each set of billboards is on a different buffer object
                (void) pBuffer->BindVertexBuffer( );
#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
                (void) pBuffer->DrawArrays(CIdvInterleavedBuffer::QUADS, 0, sBBs.m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#endif
#ifdef SPEEDTREE_DIRECTX9
                (void) pBuffer->DrawArrays(CIdvInterleavedBuffer::TRIANGLES, 0, sBBs.m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#endif

                if (nPass == 0)
                    m_sDrawStats.m_nNumBBs += sBBs.m_nNumVertBBs;
                m_sDrawStats.m_nNumDrawCalls++;
                m_sDrawStats.m_nNumTrianglesDrawn += 2 * sBBs.m_nNumVertBBs;
            }

            pBuffer = m_cCullEngine.NextBillboardCell(sBBs);
        }

        if (pFirstBuffer)
            CIdvGeometryBuffer::UnBindVertexBuffer(true);

        (void) m_cBillboardTechniques[nPass].End( );
    }
}


#ifdef SPEEDTREE_HORZ_BILLBOARDS
///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawHorzBillboards

void CSpeedTreeForest::DrawHorzBillboards(void)
{
    // how much are the horz bb's faded in
    const float c_fHorzFadeValue = CSpeedTreeRT::GetHorzBillboardFadeValue( );
#if defined(SPEEDTREE_HORZ_BILLBOARDS) && defined(SPEEDTREE_FADE_VERT_WITH_HORZ_BILLBOARDS)
    if (c_fHorzFadeValue == 0.0f)
        return;
#endif

    // no need to proceed if they're not active
    if (c_fHorzFadeValue < 0.01f)
        return;

    CSpeedTreeCullEngine::SVisibleBB sBBs;
    const CIdvInterleavedBuffer* pBuffer = m_cCullEngine.FirstBillboardCell(sBBs);

    if (pBuffer)
    {
        // bind the technique
        m_cHorzBillboardTechnique.Begin( );

        // setup static alpha test value
        CIdvState::SetAlphaFunction(CIdvState::GREATER, 84.0f);

        // pass in global horizontal fade value - this value can be tuned by calling
        // CSpeedTreeRT::SetHorzBillboardFadeAngles()
        m_conHorzBillboardFadeValue.Set1f(1.0f - c_fHorzFadeValue);

        (void) m_cHorzBillboardTechnique.CommitChanges( );

        // render billboards, cell by cell
        const CIdvInterleavedBuffer* pFirstBuffer = NULL;
        while (pBuffer)
        {
            // draw billboards
            if (sBBs.m_nNumHorzBBs > 0)
            {
                if (!pFirstBuffer)
                {
                    pFirstBuffer = pBuffer;
                    // all billboard objects shared the same vertex format, so only enable it once
                    pFirstBuffer->EnableFormat( );
                }

                // each set of billboards is on a different buffer object
                pBuffer->BindVertexBuffer( );
                int nOffset = sBBs.m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( );
                int nNumVerts = sBBs.m_nNumHorzBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( );
#if defined(SPEEDTREE_OPENGL) || defined(_XBOX)
                pBuffer->DrawArrays(CIdvInterleavedBuffer::QUADS, nOffset, nNumVerts);
#endif
#ifdef SPEEDTREE_DIRECTX9
                pBuffer->DrawArrays(CIdvInterleavedBuffer::TRIANGLES, nOffset, nNumVerts);
#endif

                m_sDrawStats.m_nNumDrawCalls++;
                m_sDrawStats.m_nNumTrianglesDrawn += 2 * sBBs.m_nNumHorzBBs;
            }

            pBuffer = m_cCullEngine.NextBillboardCell(sBBs);
        }

        if (pFirstBuffer)
            CIdvGeometryBuffer::UnBindVertexBuffer(true);

        m_cHorzBillboardTechnique.End( );
    }
}
#endif

///////////////////////////////////////////////////////////////////////  
//  DrawBox (debug)

#if defined(WIN32) && defined(SPEEDTREE_OPENGL)
void DrawBox(const float afMin[3], const float afMax[3])
{
    glBegin(GL_QUADS);
    // -z
    glVertex3f(afMin[0], afMin[1], afMin[2]);
    glVertex3f(afMin[0], afMax[1], afMin[2]);
    glVertex3f(afMax[0], afMax[1], afMin[2]);
    glVertex3f(afMax[0], afMin[1], afMin[2]);

    // +z
    glVertex3f(afMin[0], afMin[1], afMax[2]);
    glVertex3f(afMax[0], afMin[1], afMax[2]);
    glVertex3f(afMax[0], afMax[1], afMax[2]);
    glVertex3f(afMin[0], afMax[1], afMax[2]);

    // -x
    glVertex3f(afMin[0], afMin[1], afMin[2]);
    glVertex3f(afMin[0], afMin[1], afMax[2]);
    glVertex3f(afMin[0], afMax[1], afMax[2]);
    glVertex3f(afMin[0], afMax[1], afMin[2]);

    // +x
    glVertex3f(afMax[0], afMin[1], afMin[2]);
    glVertex3f(afMax[0], afMax[1], afMin[2]);
    glVertex3f(afMax[0], afMax[1], afMax[2]);
    glVertex3f(afMax[0], afMin[1], afMax[2]);

    // -y
    glVertex3f(afMin[0], afMin[1], afMin[2]);
    glVertex3f(afMax[0], afMin[1], afMin[2]);
    glVertex3f(afMax[0], afMin[1], afMax[2]);
    glVertex3f(afMin[0], afMin[1], afMax[2]);

    // +y
    glVertex3f(afMin[0], afMax[1], afMin[2]);
    glVertex3f(afMin[0], afMax[1], afMax[2]);
    glVertex3f(afMax[0], afMax[1], afMax[2]);
    glVertex3f(afMax[0], afMax[1], afMin[2]);

    glEnd( );
}
#endif


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::DrawCullRadii

void CSpeedTreeForest::DrawCullRadii(void)
{
    // currently only work on PC OpenGL
#if defined(WIN32) && defined(SPEEDTREE_OPENGL)
    // generate a sphere (first time through only)
    static GLuint uiSphereDL = 0;
    if (!uiSphereDL)
    {
        uiSphereDL = glGenLists(1);
        glNewList(uiSphereDL, GL_COMPILE);
            GLUquadricObj* pQuadric = gluNewQuadric( );
            gluSphere(pQuadric, 1.0f, 10, 10);
        glEndList( );
    }

    // setup render state for blending
    glPushAttrib(GL_ENABLE_BIT);
    glDisable(GL_VERTEX_PROGRAM_ARB);
    glDisable(GL_FRAGMENT_PROGRAM_ARB);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);

    // render each of the trees
    for (int nBase = 0; nBase < int(m_vBaseTrees.size( )); ++nBase)
    {
        float afBox[6];
        m_vBaseTrees[nBase]->GetBoundingBox(afBox);

        const CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBase);

        while (pTree)
        {
            idv::Vec3 cPos(pTree->Pos( ));

            // draw radius line from center to top
            //idv::Vec3 cCenter = (idv::Vec3(afBox + 0) + idv::Vec3(afBox + 3)) * 0.5f + cPos;
            idv::Vec3 cCenter(pTree->Pos( )[0], pTree->Pos( )[1], pTree->UpAxisCenter( ));
            float fRadius = pTree->InstanceOf( )->HeightCullRadius( ) * pTree->Scale( );
            glColor3f(1.0f, 0.0f, 0.0f);
            glBegin(GL_LINES);
                glVertex3fv(cCenter);
#ifdef SPEEDTREE_UPVECTOR_Y
                glVertex3f(cCenter[0], cCenter[1] + fRadius, cCenter[2]);
#else
                glVertex3f(cCenter[0], cCenter[1], cCenter[2] + fRadius);
#endif
            glEnd( );

            // draw bounding box
            //glPushMatrix( );
            //  glColor4f(1.0f, 1.0f, 0.0f, 0.4f);
            //  glTranslatef(cPos[0], cPos[1], cPos[2]);
            //  float afMin[3] = { afBox[0] * pTree->Scale( ), afBox[1] * pTree->Scale( ), afBox[2] * pTree->Scale( ) } ;
            //  float afMax[3] = { afBox[3] * pTree->Scale( ), afBox[4] * pTree->Scale( ), afBox[5] * pTree->Scale( ) } ;
            //  DrawBox(afMin, afMax);
            //glPopMatrix( );

            // draw sphere
            //glPushMatrix( );
            //  glColor4f(0.0f, 1.0f, 0.0f, 0.4f);
            //  idv::Vec3 cSphereCenter = cPos;//(idv::Vec3(afBox + 0) + idv::Vec3(afBox + 3)) * 0.5f + cPos;
            //  glTranslatef(cSphereCenter[0], cSphereCenter[1], cSphereCenter[2]);
            //  float fSphereRadius = pTree->InstanceOf( )->CullRadius( ) * pTree->Scale( );
            //  glScalef(fSphereRadius, fSphereRadius, fSphereRadius);
            //  glCallList(uiSphereDL);
            //glPopMatrix( );

            pTree = m_cCullEngine.Next3dTree( );
        }
    }

    // restore render stats
    glPopAttrib( );
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::LoadTextures

void CSpeedTreeForest::LoadTextures(const st_string& strTexturePath)
{
    st_string strCompositeDiffuseLeafAndFrond[2], astrCompositeBB[2], strCompositeShadow;
    ResolveCompositeTextureFilenames(strTexturePath, strCompositeDiffuseLeafAndFrond, astrCompositeBB, strCompositeShadow);

    // load leaf composite diffuse map
    if (!m_texLeavesAndFronds[CSpeedTreeRT::TL_DIFFUSE].Load(strCompositeDiffuseLeafAndFrond[c_nDiffuseLayer]))
    {
        IdvWarning("Failed to load leaf & frond diffuse composite texture [%s]", strCompositeDiffuseLeafAndFrond[c_nDiffuseLayer].c_str( ));
        // load fallback texture
        m_texLeavesAndFronds[CSpeedTreeRT::TL_DIFFUSE].LoadWhite( );
    }

#if defined(SPEEDTREE_FROND_NORMAL_MAPPING) || defined(SPEEDTREE_LEAF_NORMAL_MAPPING)
    // load leaf composite normal map
    if (!m_texLeavesAndFronds[CSpeedTreeRT::TL_NORMAL].Load(strCompositeDiffuseLeafAndFrond[c_nNormalMapLayer]))
    {
        IdvWarning("Failed to load leaf & frond normal composite texture [%s]", strCompositeDiffuseLeafAndFrond[c_nNormalMapLayer].c_str( ));
        // load fallback texture
        m_texLeavesAndFronds[CSpeedTreeRT::TL_NORMAL].LoadSolidRGBATexture("flat_normal_map", 0x7f7fffff);
    }
#endif

    // load diffuse billboard composite map
    if (!m_texBillboards[CSpeedTreeRT::TL_DIFFUSE].Load(astrCompositeBB[c_nDiffuseLayer], CIdvTexture::FILTER_NONE, CIdvTexture::FILTER_NONE))
    {
        IdvWarning("Failed to load billboard diffuse composite texture [%s]", astrCompositeBB[c_nDiffuseLayer].c_str( ));
        // load fallback texture
        m_texBillboards[CSpeedTreeRT::TL_DIFFUSE].LoadWhite( );
    }

    // load normal-map billboard composite map
    if (!m_texBillboards[CSpeedTreeRT::TL_NORMAL].Load(astrCompositeBB[c_nNormalMapLayer], CIdvTexture::FILTER_NONE, CIdvTexture::FILTER_NONE))
    {
        IdvWarning("Failed to load billboard normal-map composite texture [%s]", astrCompositeBB[c_nNormalMapLayer].c_str( ));
        // load fallback texture
        m_texBillboards[CSpeedTreeRT::TL_NORMAL].LoadSolidRGBATexture("flat_normal_map", 0x7f7fffff);
    }


    // load self-shadow composite map
    if (strCompositeShadow.empty( ))
        m_texSelfShadow.LoadWhite( );
    else if (!m_texSelfShadow.Load(strCompositeShadow))
    {
        IdvWarning("Failed to load self-shadow composite texture [%s]", strCompositeShadow.c_str( ));
        // load fallback texture
        m_texSelfShadow.LoadWhite( );
    }

    // load white map to use when layers are missing (like the branch detail layer) 
    (void) m_texWhite.LoadWhite( ); // don't need to warn if failure
    (void) m_texNoDetail.LoadSolidRGBATexture("no_detail", 0xffffff00); // don't need to warn if failure
    (void) m_texFlatNormalMap.LoadSolidRGBATexture("flat_normal_map", 0x7f7fffff);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::LoadShaders
//
//  Shader loading is handled completely differently on PS3.

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
bool CSpeedTreeForest::LoadShaders(void)
{
    bool bSuccess = false;

    if (!VerifyShaderFiles( ))
        return false;

    // setup shader #defines - vector is formatted in pairs of STL strings - first of pair is macro name, second is macro value
    st_vector_string vShaderDefines;
#ifdef SPEEDTREE_DIRECTX9
    vShaderDefines.push_back("SPEEDTREE_DIRECTX9");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
    vShaderDefines.push_back("SPEEDTREE_BRANCH_DETAIL_LAYER");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_UPVECTOR_Y
    vShaderDefines.push_back("SPEEDTREE_UPVECTOR_Y");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_USE_FOG
    if (m_fFogStart != -1.0f && m_fFogEnd != -1.0f)
    {
        vShaderDefines.push_back("SPEEDTREE_USE_FOG");
        vShaderDefines.push_back("Doesn't matter");
    }
#endif
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
    vShaderDefines.push_back("SPEEDTREE_SELF_SHADOW_LAYER");
    vShaderDefines.push_back("Doesn't matter");
#endif

#ifdef SPEEDTREE_BILLBOARD_NORMAL_MAPPING
    vShaderDefines.push_back("SPEEDTREE_BILLBOARD_NORMAL_MAPPING");
    vShaderDefines.push_back("Doesn't matter");
#endif

#ifdef SPEEDTREE_HORZ_BILLBOARDS
    vShaderDefines.push_back("SPEEDTREE_HORZ_BILLBOARDS");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_FADE_VERT_WITH_HORZ_BILLBOARDS
    vShaderDefines.push_back("SPEEDTREE_FADE_VERT_WITH_HORZ_BILLBOARDS");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_BRANCH_NORMAL_MAPPING
    vShaderDefines.push_back("SPEEDTREE_BRANCH_NORMAL_MAPPING");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_FROND_NORMAL_MAPPING
    vShaderDefines.push_back("SPEEDTREE_FROND_NORMAL_MAPPING");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_LEAF_NORMAL_MAPPING
    vShaderDefines.push_back("SPEEDTREE_LEAF_NORMAL_MAPPING");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_BRANCH_FADING
    vShaderDefines.push_back("SPEEDTREE_BRANCH_FADING");
    vShaderDefines.push_back("Doesn't matter");
#endif
#ifdef SPEEDTREE_WORLD_TRANSLATE
    vShaderDefines.push_back("SPEEDTREE_WORLD_TRANSLATE");
    vShaderDefines.push_back("Doesn't matter");
#endif

    vShaderDefines.push_back("SPEEDTREE_NUM_WIND_MATRICES");
    vShaderDefines.push_back(IdvFormatString("%d", c_nNumWindMatricesPerSource));

    vShaderDefines.push_back("SPEEDTREE_MAX_NUM_LEAF_ANGLES");
    vShaderDefines.push_back(IdvFormatString("%d", c_nNumLeafAnglesPerSource));

    // find the number of 360 billboard images used by all base trees
    vShaderDefines.push_back("SPEEDTREE_NUM_360_IMAGES");
    int nNum360TexCoords = st_max(4, int(m_v360TexCoordTable.size( )));
    st_assert(nNum360TexCoords % 4 == 0);
    vShaderDefines.push_back(IdvFormatString("%d", nNum360TexCoords / 4));

    // take a guess at whether 360 billboards should be supported
    m_b360BillboardsSupported = (nNum360TexCoords / 4) / int(m_vBaseTrees.size( )) > 1;
    if (m_b360BillboardsSupported)
    {
        vShaderDefines.push_back("SPEEDTREE_360_BILLBOARDS");
        vShaderDefines.push_back("Doesn't matter");
    }
    
    // load shader
    const st_string strShaderFilename = m_strShaderPath + st_string(c_pSpeedTreeShaderFilename);
    const st_string strShaderError = m_cEffect.Load(strShaderFilename, vShaderDefines);
    if (strShaderError.empty( ))
    {
        // find techniques
        m_cBranchTechnique = m_cEffect.GetTechnique("Branches");
        m_cFrondTechnique = m_cEffect.GetTechnique("Fronds");
        m_cLeafCardTechnique = m_cEffect.GetTechnique("LeafCards");
        m_cLeafMeshTechnique = m_cEffect.GetTechnique("LeafMeshes");
#if defined(SPEEDTREE_OPENGL) && !defined(PS3)
        st_string strFailureHint = IdvFormatString("The number of 360 billboards [%d] may exceed the available shader constants for the compile target specified in CommpileCommands.fx", nNum360TexCoords / 4);
#else
        st_string strFailureHint;
#endif
        m_cBillboardTechniques[0] = m_cEffect.GetTechnique("Billboards1", strFailureHint.empty( ) ? NULL : strFailureHint.c_str( ));
        m_cBillboardTechniques[1] = m_cEffect.GetTechnique("Billboards2", strFailureHint.empty( ) ? NULL : strFailureHint.c_str( ));
        st_assert(m_cBranchTechnique.IsValid( ));
        st_assert(m_cFrondTechnique.IsValid( ));
        st_assert(m_cLeafCardTechnique.IsValid( ));
        st_assert(m_cLeafMeshTechnique.IsValid( ));
        st_assert(m_cBillboardTechniques[0].IsValid( ));
        st_assert(m_cBillboardTechniques[1].IsValid( ));
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        m_cHorzBillboardTechnique = m_cEffect.GetTechnique("HorzBillboards");
        st_assert(m_cHorzBillboardTechnique.IsValid( ));
#endif

        // find constants
        (void) m_cEffect.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cEffect.GetConstant(m_conTreePos, "g_vTreePos");
        (void) m_cEffect.GetConstant(m_conTreeRotationTrig, "g_vTreeRotationTrig");
        (void) m_cEffect.GetConstant(m_conWindMatrices, "g_amWindMatrices");
        (void) m_cEffect.GetConstant(m_conWindMatrixOffset, "g_fWindMatrixOffset");
        (void) m_cEffect.GetConstant(m_conLightDir, "g_vLightDir");
        (void) m_cEffect.GetConstant(m_conLightColor, "g_vLightDiffuse");
        (void) m_cEffect.GetConstant(m_conLightColor_PS, "g_vLightDiffuse");
        (void) m_cEffect.GetConstant(m_conAmbientMaterial, "g_vMaterialAmbient");
        (void) m_cEffect.GetConstant(m_conDiffuseMaterial, "g_vMaterialDiffuse");
        (void) m_cEffect.GetConstant(m_conAmbientScale, "g_fAmbientScale");
        (void) m_cEffect.GetConstant(m_conDiffuseScale, "g_fDiffuseScale");
#if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
    #ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_cEffect.GetConstant(m_conSelfShadowMap, "samSelfShadowMap");
    #endif
        (void) m_cEffect.GetConstant(m_conDiffuseCompositeLeafMap, "samCompositeDiffuseLeafMap");
        (void) m_cEffect.GetConstant(m_conNormalCompositeLeafMap, "samCompositeNormalLeafMap");
#else
    #ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_cEffect.GetConstant(m_conSelfShadowMap, "g_tSelfShadowMap");
    #endif
        (void) m_cEffect.GetConstant(m_conDiffuseCompositeLeafMap, "g_tCompositeDiffuseLeafMap");
        (void) m_cEffect.GetConstant(m_conNormalCompositeLeafMap, "g_tCompositeNormalLeafMap");
#endif
        (void) m_cEffect.GetConstant(m_conCameraAngles, "g_vCameraAngles");
        (void) m_cEffect.GetConstant(m_conCameraAzimuthTrig, "g_vCameraAzimuthTrig");
        (void) m_cEffect.GetConstant(m_conFogColor, "g_vFogColor");
        (void) m_cEffect.GetConstant(m_conFogParams, "g_vFogParams");
#ifdef SPEEDTREE_BRANCH_FADING
        (void) m_cEffect.GetConstant(m_conBranchLodValues, "g_vBranchLodValues");
#endif
#ifdef SPEEDTREE_WORLD_TRANSLATE
        (void) m_cEffect.GetConstant(m_conCameraPos, "g_vCameraPos");
#endif

        // branch-specific
#if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
        (void) m_cEffect.GetConstant(m_conBranchDiffuseMap, "samBranchDiffuseMap");
        (void) m_cEffect.GetConstant(m_conBranchNormalMap, "samBranchNormalMap");
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
        (void) m_cEffect.GetConstant(m_conBranchDetailMap, "samBranchDetailMap");
#endif
#else // SPEEDTREE_OPENGL
        (void) m_cEffect.GetConstant(m_conBranchDiffuseMap, "g_tBranchDiffuseMap");
        (void) m_cEffect.GetConstant(m_conBranchNormalMap, "g_tBranchNormalMap");
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
        (void) m_cEffect.GetConstant(m_conBranchDetailMap, "g_tBranchDetailMap");
#endif
#endif // SPEEDTREE_OPENGL

        // leaf-specific
        (void) m_cEffect.GetConstant(m_conLeafCardAngles, "g_avLeafAngles");
        (void) m_cEffect.GetConstant(m_conLeafCardAngleScalars, "g_vLeafAngleScalars");
        (void) m_cEffect.GetConstant(m_conLeafMeshAngles, "g_avLeafAngles");
        (void) m_cEffect.GetConstant(m_conLeafMeshAngleScalars, "g_vLeafAngleScalars");
        (void) m_cEffect.GetConstant(m_conLeafLightingAdjust, "g_fLeafLightingAdjust");

        // billboard-specific
#if defined(SPEEDTREE_OPENGL) || (defined(SPEEDTREE_FX_LITE) && defined(_XBOX))
        (void) m_cEffect.GetConstant(m_conBillboardDiffuseMap, "samBillboardDiffuseMap");
        (void) m_cEffect.GetConstant(m_conBillboardNormalMap, "samBillboardNormalMap");
#else
        (void) m_cEffect.GetConstant(m_conBillboardDiffuseMap, "g_tBillboardDiffuseMap");
        (void) m_cEffect.GetConstant(m_conBillboardNormalMap, "g_tBillboardNormalMap");
#endif
        (void) m_cEffect.GetConstant(m_con360TexCoords, "g_v360TexCoords");
        (void) m_cEffect.GetConstant(m_conLightAdjustment, "g_fBillboardLightAdjust");
        for (int nPass = 0; nPass < 2; ++nPass)
        {
            (void) m_cEffect.GetConstant(m_conSpecialAzimuth[nPass], "g_fSpecialAzimuth");
            (void) m_cEffect.GetConstant(m_conBBNormals[nPass], "g_amBBNormals");
            (void) m_cEffect.GetConstant(m_conBBBinormals[nPass], "g_amBBBinormals");
            (void) m_cEffect.GetConstant(m_conBBTangents[nPass], "g_amBBTangents");
        }
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        (void) m_cEffect.GetConstant(m_conHorzBillboardFadeValue, "g_fHorzBillboardFadeValue");
#endif

#ifdef SPEEDTREE_OPENGL
        if (!m_cBranchTechnique.QueryPrograms("BranchVS", "BranchPS"))
            IdvError("Failed to find branch CG programs\n");
        if (!m_cFrondTechnique.QueryPrograms("FrondVS", "FrondPS"))
            IdvError("Failed to find frond CG programs\n");
        if (!m_cLeafCardTechnique.QueryPrograms("LeafCardVS", "LeafPS"))
            IdvError("Failed to find leaf card CG programs\n");
        if (!m_cLeafMeshTechnique.QueryPrograms("LeafMeshVS", "LeafPS"))
            IdvError("Failed to find leaf mesh CG programs\n");
        if (!m_cBillboardTechniques[0].QueryPrograms("Billboard1VS", "BillboardPS"))
            IdvError("Failed to find billboard0 CG programs\n");
        if (!m_cBillboardTechniques[1].QueryPrograms("Billboard2VS", "BillboardPS"))
            IdvError("Failed to find billboard1 CG programs\n");
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        if (!m_cHorzBillboardTechnique.QueryPrograms("HorzBillboardVS", "BillboardPS"))
            IdvError("Failed to find horz billboard CG programs\n");
#endif
#endif

        bSuccess = true;
    }
    else
        IdvError("Failed to load FX file [%s]: %s\n", strShaderFilename.c_str( ), strShaderError.c_str( ));

    return bSuccess;
}

#else // !SPEEDTREE_LOAD_BINARY_SHADERS

// PLAYSTATION3 version
bool CSpeedTreeForest::LoadShaders(void)
{
    bool bSuccess = false;

    // get shader path and adjust based on platform
    st_string strFullPath = m_strShaderPath + st_string(c_pSpeedTreeShaderFilename);

    // branch
    st_string strError = m_cBranchTechnique.LoadBinary(strFullPath.c_str( ), "BranchVS", "BranchPS");

    // frond
    if (strError.empty( ))
        strError = m_cFrondTechnique.LoadBinary(strFullPath.c_str( ), "FrondVS", "FrondPS");

    // leaf cards
    if (strError.empty( ))
        strError = m_cLeafCardTechnique.LoadBinary(strFullPath.c_str( ), "LeafCardVS", "LeafCardPS");

    // leaf meshes
    if (strError.empty( ))
        strError = m_cLeafMeshTechnique.LoadBinary(strFullPath.c_str( ), "LeafMeshVS", "LeafMeshPS");

    // billboard1
    if (strError.empty( ))
        strError = m_cBillboardTechniques[0].LoadBinary(strFullPath.c_str( ), "Billboard1VS", "BillboardPS");

    // billboard2
    if (strError.empty( ))
        strError = m_cBillboardTechniques[1].LoadBinary(strFullPath.c_str( ), "Billboard2VS", "BillboardPS");
    m_b360BillboardsSupported = true;

    // horz billboard
#ifdef SPEEDTREE_HORZ_BILLBOARDS
    if (strError.empty( ))
        strError = m_cHorzBillboardTechnique.LoadBinary(strFullPath.c_str( ), "HorzBillboardVS", "BillboardPS");
#endif

    if (!strError.empty( ))
    {
        IdvError("failed to load shaders: %s\n", strError.c_str( ));
    }
    else
    {
        // shared parameters
        (void) m_cBranchTechnique.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cBranchTechnique.GetConstant(m_conTreePos, "g_vTreePos");
        (void) m_cBranchTechnique.GetConstant(m_conTreeRotationTrig, "g_vTreeRotationTrig");
        (void) m_cBranchTechnique.GetConstant(m_conWindMatrices, "g_amWindMatrices");
        (void) m_cBranchTechnique.GetConstant(m_conWindMatrixOffset, "g_fWindMatrixOffset");
        (void) m_cBranchTechnique.GetConstant(m_conLightDir, "g_vLightDir");
        (void) m_cBranchTechnique.GetConstant(m_conLightColor, "g_vLightDiffuse");
        (void) m_cBranchTechnique.GetConstant(m_conLightColor_PS, "g_vLightDiffuse", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conAmbientMaterial, "g_vMaterialAmbient", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conDiffuseMaterial, "g_vMaterialDiffuse");
        (void) m_cBranchTechnique.GetConstant(m_conAmbientScale, "g_fAmbientScale", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conDiffuseScale, "g_fDiffuseScale", CIdvTechnique::PIXEL_SHADER);
#ifdef SPEEDTREE_OPENGL
    #ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_cBranchTechnique.GetConstant(m_conSelfShadowMap, "samSelfShadowMap", CIdvTechnique::PIXEL_SHADER);
    #endif
        (void) m_cFrondTechnique.GetConstant(m_conDiffuseCompositeLeafMap , "samCompositeDiffuseLeafMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cFrondTechnique.GetConstant(m_conNormalCompositeLeafMap, "samCompositeNormalLeafMap", CIdvTechnique::PIXEL_SHADER);
#else
    #ifdef SPEEDTREE_SELF_SHADOW_LAYER
        (void) m_cBranchTechnique.GetConstant(m_conSelfShadowMap, "g_tSelfShadowMap", CIdvTechnique::PIXEL_SHADER);
    #endif
        (void) m_cFrondTechnique.GetConstant(m_conDiffuseCompositeLeafMap, "g_tCompositeDiffuseLeafMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cFrondTechnique.GetConstant(m_conNormalCompositeLeafMap, "g_tCompositeNormalLeafMap", CIdvTechnique::PIXEL_SHADER);
#endif
        (void) m_cBranchTechnique.GetConstant(m_conFogColor, "g_vFogColor", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conFogParams, "g_vFogParams");
#ifdef SPEEDTREE_BRANCH_FADING
        (void) m_cBranchTechnique.GetConstant(m_conBranchLodValues, "g_vBranchLodValues");
#endif
#ifdef SPEEDTREE_WORLD_TRANSLATE
        (void) m_cBranchTechnique.GetConstant(m_conCameraPos, "g_vCameraPos");
#endif

        // branch-specific
#ifdef SPEEDTREE_OPENGL
        (void) m_cBranchTechnique.GetConstant(m_conBranchDiffuseMap, "samBranchDiffuseMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conBranchNormalMap, "samBranchNormalMap", CIdvTechnique::PIXEL_SHADER);
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
        (void) m_cBranchTechnique.GetConstant(m_conBranchDetailMap, "samBranchDetailMap", CIdvTechnique::PIXEL_SHADER);
#endif
#else // SPEEDTREE_OPENGL
        (void) m_cBranchTechnique.GetConstant(m_conBranchDiffuseMap, "g_tBranchDiffuseMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBranchTechnique.GetConstant(m_conBranchNormalMap, "g_tBranchNormalMap", CIdvTechnique::PIXEL_SHADER);
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
        (void) m_cBranchTechnique.GetConstant(m_conBranchDetailMap, "g_tBranchDetailMap", CIdvTechnique::PIXEL_SHADER);
#endif
#endif // SPEEDTREE_OPENGL

        // leaf-specific
        (void) m_cLeafCardTechnique.GetConstant(m_conLeafCardAngles, "g_avLeafAngles");
        (void) m_cLeafCardTechnique.GetConstant(m_conLeafCardAngleScalars, "g_vLeafAngleScalars");
        (void) m_cLeafMeshTechnique.GetConstant(m_conLeafMeshAngles, "g_avLeafAngles");
        (void) m_cLeafMeshTechnique.GetConstant(m_conLeafMeshAngleScalars, "g_vLeafAngleScalars");
        (void) m_cLeafCardTechnique.GetConstant(m_conLeafLightingAdjust, "g_fLeafLightingAdjust", CIdvTechnique::PIXEL_SHADER);
        (void) m_cLeafCardTechnique.GetConstant(m_conCameraAngles, "g_vCameraAngles");

        // billboard-specific
#ifdef SPEEDTREE_OPENGL
        (void) m_cBillboardTechniques[0].GetConstant(m_conBillboardDiffuseMap, "samBillboardDiffuseMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBillboardTechniques[0].GetConstant(m_conBillboardNormalMap, "samBillboardNormalMap", CIdvTechnique::PIXEL_SHADER);
#else
        (void) m_cBillboardTechniques[0].GetConstant(m_conBillboardDiffuseMap, "g_tBillboardDiffuseMap", CIdvTechnique::PIXEL_SHADER);
        (void) m_cBillboardTechniques[0].GetConstant(m_conBillboardNormalMap, "g_tBillboardNormalMap", CIdvTechnique::PIXEL_SHADER);
#endif
        (void) m_cBillboardTechniques[0].GetConstant(m_con360TexCoords, "g_v360TexCoords");
        (void) m_cBillboardTechniques[0].GetConstant(m_conCameraAzimuthTrig, "g_vCameraAzimuthTrig");
        (void) m_cBillboardTechniques[0].GetConstant(m_conLightAdjustment, "g_fBillboardLightAdjust", CIdvTechnique::PIXEL_SHADER);
        for (int nPass = 0; nPass < 2; ++nPass)
        {
            (void) m_cBillboardTechniques[nPass].GetConstant(m_conSpecialAzimuth[nPass], "g_fSpecialAzimuth");
            (void) m_cBillboardTechniques[nPass].GetConstant(m_conBBNormals[nPass], "g_amBBNormals");
            (void) m_cBillboardTechniques[nPass].GetConstant(m_conBBBinormals[nPass], "g_amBBBinormals");
            (void) m_cBillboardTechniques[nPass].GetConstant(m_conBBTangents[nPass], "g_amBBTangents");
        }
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        (void) m_cBillboardTechniques[0].GetConstant(m_conHorzBillboardFadeValue, "g_fHorzBillboardFadeValue");
#endif

        bSuccess = true;
    }

    return bSuccess;
}

#endif // !SPEEDTREE_LOAD_BINARY_SHADERS


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::SetLighting

void CSpeedTreeForest::SetLighting(const float afLightDir[3], const float afLightColor[3], float fLightScale)
{
    memcpy(m_afLightDir, afLightDir, 3 * sizeof(float));
    memcpy(m_afLightColor, afLightColor, 3 * sizeof(float));
    m_fLightScale = fLightScale;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PrintVersion

void CSpeedTreeForest::PrintVersion(void)
{
    IdvReport("\n** Version **\n\n");
    IdvReport("  SpeedTreeRT v4.2 Reference Application (c) 2002-2008\n");
    IdvReport("  Library: %s\n", CSpeedTreeRT::Version( ));
#ifdef SPEEDTREE_DIRECTX9
#ifdef _XBOX
    IdvReport("  Platform: Xbox 360\n");
#else
    IdvReport("  Platform: DirectX 9.0c (Windows)\n");
#endif
#elif PS3
    IdvReport("  Platform: PLAYSTATION(r)3\n");
#elif SPEEDTREE_OPENGL
    IdvReport("  Platform: OpenGL (Windows)\n");
#endif
    IdvReport(" \n");
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PrintKeys

void CSpeedTreeForest::PrintKeys(void)
{
#if !defined(_XBOX) && !defined(PS3)
    IdvReport("\n** Key Bindings **\n\n");
    IdvReport("  W,A,S,D          Navigation (along with mouse)\n");
    IdvReport("  + SHIFT          Increase navigation speed\n");
    IdvReport("  + CTRL           Decrease navigation speed\n");
    IdvReport("  B                Toggle branch geometry\n");
    IdvReport("  F                Toggle frond geometry\n");
    IdvReport("  L                Toggle leaf geometry\n");
    IdvReport("  Z                Toggle billboard geometry\n");
    IdvReport("  C                Toggle manual/auto camera\n");
    IdvReport("  X (hold)         Rotate light around up-axis\n");
    IdvReport("  O                Toggle forest overlay\n");
    IdvReport("  <, > (hold)      Overlay zoom\n");
    IdvReport("  [, ] (hold)      Rotate trees\n");
    IdvReport("  T                Toggle alpha testing\n");
    IdvReport("  I                Toggle wireframe\n");
    IdvReport("  N                Toggle normal mapping\n");
    IdvReport("  1...9            Switch forests (if specified on command-line)\n");
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
    IdvReport("  SPACE            Fire local wind source (hold to charge)\n");
    IdvReport("  Up/Down Arrows   Change local wind source type\n");
#endif
    IdvReport("  ESC              Quit\n");
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PrintMouseControls

void CSpeedTreeForest::PrintMouseControls(void)
{
#if !defined(_XBOX) && !defined(PS3)
    IdvReport("\n** Mouse Controls **\n\n");
    IdvReport("  Button  Motion       Action\n");
    IdvReport("  ------  ------       ------\n");
    IdvReport("  Left    up/down      Move forward/backward\n");
    IdvReport("  Left    left/right   Look left/right\n");
    IdvReport("  Middle  any          Free look\n");
    IdvReport("  Right   any          Strafe\n");
#endif
}


///////////////////////////////////////////////////////////////////////  
//  GetMapName

inline const char* GetMapName(const char* pRawName)
{
    if (strlen(pRawName) > 0)
        return pRawName;
    else
        return "UNASSIGNED";
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::PrintSpeedTreeModels

void CSpeedTreeForest::PrintSpeedTreeModels(bool bVerbose) const
{
    // count the total number of 360 billboards
    int nTotal360Billboards = 0;
    int nBase = 0;
    for (nBase = 0; nBase < int(m_vBaseTrees.size( )); ++nBase)
        nTotal360Billboards += m_vBaseTrees[nBase]->GetDrawData( ).m_nNum360Billboards;

    for (nBase = 0; nBase < int(m_vBaseTrees.size( )); ++nBase)
    {
        CSpeedTreeWrapper* pBase = m_vBaseTrees[nBase];

        if (bVerbose)
            IdvReport(" \n");
        IdvReport(" \n    Model: [%s]\n", IdvNoPath(pBase->GetName( )).c_str( ));

        // triangle counts
        if (bVerbose)
        {
            int nBranches = 0;
            int nFronds = 0;
            int nLeaves = 0;
            pBase->GetTriangleCounts(nBranches, nFronds, nLeaves);
            IdvReport("    Triangles -\n");
            IdvReport("      Branches: %d, Fronds: %d, Leaves: %d, Total: %d\n", nBranches, nFronds, nLeaves, nBranches + nFronds + nLeaves);
    
            // billboards
            IdvReport("    Billboard count: [%d of %d]\n",
                pBase->GetDrawData( ).m_nNum360Billboards, nTotal360Billboards);

            // textures
            IdvReport("    Textures -\n");
            CSpeedTreeRT::SMapBank sMaps;
            pBase->GetMapBank(sMaps);

            // branch textures
            const char* pMap = sMaps.m_pBranchMaps[CSpeedTreeRT::TL_DIFFUSE];
            IdvReport("          Branch Diffuse: [%s]\n", GetMapName(pMap));
#ifdef SPEEDTREE_BRANCH_NORMAL_MAPPING
            pMap = sMaps.m_pBranchMaps[CSpeedTreeRT::TL_NORMAL];
            IdvReport("           Branch Normal: [%s]\n", GetMapName(pMap));
#endif
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
            pMap = sMaps.m_pBranchMaps[CSpeedTreeRT::TL_DETAIL];
            IdvReport("           Branch Detail: [%s]\n", GetMapName(pMap));
#endif

            // leaf/frond composite maps
            pMap = sMaps.m_pCompositeMaps[CSpeedTreeRT::TL_DIFFUSE];
            IdvReport("      Leaf/Frond Diffuse: [%s]\n", GetMapName(pMap));
#if defined(SPEEDTREE_FROND_NORMAL_MAPPING) || defined(SPEEDTREE_LEAF_NORMAL_MAPPING)
            pMap = sMaps.m_pCompositeMaps[CSpeedTreeRT::TL_NORMAL];
            IdvReport("       Leaf/Frond Normal: [%s]\n", GetMapName(pMap));
#endif

            // billboards
            pMap = sMaps.m_pBillboardMaps[CSpeedTreeRT::TL_DIFFUSE];
            IdvReport("       Billboard Diffuse: [%s]\n", GetMapName(pMap));
#ifdef SPEEDTREE_BILLBOARD_NORMAL_MAPPING
            pMap = sMaps.m_pBillboardMaps[CSpeedTreeRT::TL_NORMAL];
            IdvReport("        Billboard Normal: [%s]\n", GetMapName(pMap));
#endif

            // self-shadow
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
            pMap = sMaps.m_pSelfShadowMap;
            IdvReport("         Self-shadow Map: [%s]\n", GetMapName(pMap));
#endif

            // wind
            IdvReport("    Wind -\n");
            CSpeedWind* pGeneralWind = pBase->GetGeneralWind( );
            IdvReport("      SpeedWind INI file: [%s]\n", pGeneralWind ? pGeneralWind->GetFilename( ) : "NONE");
            IdvReport("       Wind Matrix Count: %d\n", c_nNumWindMatricesPerSource);
            IdvReport("        Leaf Angle Count: %d\n", c_nNumLeafAnglesPerSource);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::SpinTrees

void CSpeedTreeForest::SpinTrees(float fAngleInc)
{
    // only rotate the 3D trees
    int nNumBaseTrees = int(m_vBaseTrees.size( ));
    for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
    {
        CSpeedTreeInstance* pTree = m_cCullEngine.First3dTree(nBaseIndex);
        while (pTree)
        {
            float fAngle = pTree->Rotation( );
            fAngle += fAngleInc;
            if (fAngle >= 2.0f * idv::Pi)
                fAngle = 0.0f;
            if (fAngle < 0.0f)
                fAngle = 2.0f * idv::Pi;
            pTree->SetRotation(fAngle);

            pTree = m_cCullEngine.Next3dTree( );
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::AddBaseTree

void CSpeedTreeForest::AddBaseTree(CSpeedTreeWrapper* pTree)
{
    pTree->SetSortIndex(int(m_vBaseTrees.size( )));
    m_vBaseTrees.push_back(pTree);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::UploadBillboardData

void CSpeedTreeForest::UploadBillboardData(bool bLeaves, int nPass)
{
    // query camera angles
    float fCameraAzimuth, fCameraPitch;
    CSpeedTreeRT::GetCameraAngles(fCameraAzimuth, fCameraPitch);

    // adjust azimuth from range [-180,180] to [0,360]
    fCameraAzimuth = idv::DegToRad(fCameraAzimuth);
    if (fCameraAzimuth < 0.0f)
        fCameraAzimuth += idv::TwoPi;

    // upload to leaf shader
    if (bLeaves)
    {
        (void) m_conCameraAngles.Set2f(fCameraAzimuth, idv::DegToRad(fCameraPitch));
    }
    // upload to billboard shader
    else
    {
        // query RT for camera data
        float afCameraPos[3], afCameraDir[3];
        CSpeedTreeRT::GetCamera(afCameraPos, afCameraDir);

        // prep azimuth for use in shader
        afCameraDir[0] = -afCameraDir[0];
        afCameraDir[1] = -afCameraDir[1];
        afCameraDir[2] = -afCameraDir[2];
#ifdef SPEEDTREE_UPVECTOR_Y
        float fBillboardAzimuth = atan2f(afCameraDir[2], -afCameraDir[0]);
#else
        float fBillboardAzimuth = atan2f(afCameraDir[1], afCameraDir[0]);
#endif
        if (fBillboardAzimuth < 0.0f)
            fBillboardAzimuth += idv::TwoPi;
        else if (fBillboardAzimuth >= idv::TwoPi)
            fBillboardAzimuth = fmod(fBillboardAzimuth, idv::TwoPi);

        // upload angles to shader
        (void) m_conCameraAngles.Set2f(fCameraAzimuth, idv::DegToRad(fCameraPitch));
        (void) m_conCameraAzimuthTrig.Set4f(sinf(-fCameraAzimuth), cosf(-fCameraAzimuth), -sinf(-fCameraAzimuth), 0.0f);
        (void) m_conSpecialAzimuth[nPass].Set1f(fBillboardAzimuth);

        // get updated billboard attributes
        CSpeedTreeRT::SGeometry::S360Billboard sBillboard;
        CSpeedTreeRT::UpdateBillboardLighting(sBillboard);

        // normals
        float afFourNormals[4][4] =
        {
            { sBillboard.m_pNormals[0], sBillboard.m_pNormals[1], sBillboard.m_pNormals[2], 0.0f },
            { sBillboard.m_pNormals[3], sBillboard.m_pNormals[4], sBillboard.m_pNormals[5], 0.0f },
            { sBillboard.m_pNormals[6], sBillboard.m_pNormals[7], sBillboard.m_pNormals[8], 0.0f },
            { sBillboard.m_pNormals[9], sBillboard.m_pNormals[10], sBillboard.m_pNormals[11], 0.0f },
        };
        (void) m_conBBNormals[nPass].SetMatrixTranspose((const float*) afFourNormals);

        // binormals
        float afFourBinormals[4][4] =
        {
            { sBillboard.m_pBinormals[0], sBillboard.m_pBinormals[1], sBillboard.m_pBinormals[2], 0.0f },
            { sBillboard.m_pBinormals[3], sBillboard.m_pBinormals[4], sBillboard.m_pBinormals[5], 0.0f },
            { sBillboard.m_pBinormals[6], sBillboard.m_pBinormals[7], sBillboard.m_pBinormals[8], 0.0f },
            { sBillboard.m_pBinormals[9], sBillboard.m_pBinormals[10], sBillboard.m_pBinormals[11], 0.0f },
        };
        (void) m_conBBBinormals[nPass].SetMatrixTranspose((const float*) afFourBinormals);

        // tangents
        float afFourTangents[4][4] =
        {
            { sBillboard.m_pTangents[0], sBillboard.m_pTangents[1], sBillboard.m_pTangents[2], 0.0f },
            { sBillboard.m_pTangents[3], sBillboard.m_pTangents[4], sBillboard.m_pTangents[5], 0.0f },
            { sBillboard.m_pTangents[6], sBillboard.m_pTangents[7], sBillboard.m_pTangents[8], 0.0f },
            { sBillboard.m_pTangents[9], sBillboard.m_pTangents[10], sBillboard.m_pTangents[11], 0.0f },
        };
        (void) m_conBBTangents[nPass].SetMatrixTranspose((const float*) afFourTangents);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::Advance

void CSpeedTreeForest::Advance(float fTime, bool bAdvanceSources)
{
    m_fTime = fTime;

    int nNumBaseTrees = int(m_vBaseTrees.size( ));
    for (int nBase = 0; nBase < nNumBaseTrees; ++nBase)
        m_vBaseTrees[nBase]->AdvanceSpeedWind(fTime);

    m_sDrawStats.Reset( );
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    m_sDrawStats.m_fLocalComputeTime = m_cLocalWindEngine.Compute(&m_cCullEngine, int(m_vBaseTrees.size( )), fTime, bAdvanceSources);
#else
    st_unreferenced_parameter(bAdvanceSources);
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::UploadLightAdjustment

void CSpeedTreeForest::UploadLightAdjustment(void)
{
    // get camera direction
    idv::Vec3 cCamPos, cCamDir;
    CSpeedTreeRT::GetCamera(cCamPos, cCamDir); // cCamPos will not be used
    cCamDir.Normalize( );

#ifdef SPEEDTREE_UPVECTOR_Y
    idv::Vec3 cLightDirFlat(-m_afLightDir[0], 0.0f, m_afLightDir[2]);
    idv::Vec3 cCameraDirFlat(-cCamDir[0], 0.0f, cCamDir[2]);
#else
    idv::Vec3 cLightDirFlat(m_afLightDir[0], m_afLightDir[1], 0.0f);
    idv::Vec3 cCameraDirFlat(cCamDir[0], cCamDir[1], 0.0f);
#endif
    cLightDirFlat.Normalize( );
    cCameraDirFlat.Normalize( );
    float fDot = (cLightDirFlat.Dot(cCameraDirFlat) + 1.0f) * 0.5f;

    (void) m_conLightAdjustment.Set1f(1.0f - fDot);
}


#ifdef SPEEDTREE_PRINT_MAP_BANK

///////////////////////////////////////////////////////////////////////  
//  PrintMapBank

static void PrintMapBank(const CSpeedTreeRT::SMapBank& sBank)
{
    // branch maps
    IdvReport("\tBranch maps:\n");
    for (int i = 0; i < CSpeedTreeRT::TL_SHADOW; ++i)
        if (sBank.m_pBranchMaps[i] && strlen(sBank.m_pBranchMaps[i]) > 0)
            IdvReport("\t\t[%8s]: %s\n", CSpeedTreeRT::GetTextureLayerName(CSpeedTreeRT::ETextureLayers(i)), sBank.m_pBranchMaps[i]);

    // leaf & frond composite maps (can also hold billboard maps)
    IdvReport("\tLeaf & frond composite maps:\n");
    for (int i = 0; i < CSpeedTreeRT::TL_SHADOW; ++i)
        if (sBank.m_pCompositeMaps[i] && strlen(sBank.m_pCompositeMaps[i]) > 0)
            IdvReport("\t\t[%8s]: %s\n", CSpeedTreeRT::GetTextureLayerName(CSpeedTreeRT::ETextureLayers(i)), sBank.m_pCompositeMaps[i]);

    // billboard composite maps
    IdvReport("\tBillboard composite maps:\n");
    for (int i = 0; i < CSpeedTreeRT::TL_SHADOW; ++i)
        if (sBank.m_pBillboardMaps[i] && strlen(sBank.m_pBillboardMaps[i]) > 0)
            IdvReport("\t\t[%8s]: %s\n", CSpeedTreeRT::GetTextureLayerName(CSpeedTreeRT::ETextureLayers(i)), sBank.m_pBillboardMaps[i]);

    // self shadow map (one)
    IdvReport("\tSelf-shadow map:\n");
    IdvReport("\t\t%s\n", (sBank.m_pSelfShadowMap && strlen(sBank.m_pSelfShadowMap) > 0) ? sBank.m_pSelfShadowMap : "[None");

    // will not print m_pLeafMaps or m_pFrondMaps as the reference application
    // will never use these filenames
}
#endif


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::UploadLightAdjustment
//
//  To resolve potentially conflicting composite filenames, tree models
//  are queried until one is found that exists.  If another is found that
//  exists, then a warning is issued.

void CSpeedTreeForest::ResolveCompositeTextureFilenames(const st_string& strTexturePath, st_string strCompositeLeafAndFrond[2], st_string strCompositeBB[2], st_string& strCompositeShadow)
{
    CSpeedTreeWrapper* pLeafMapTree = NULL;
    CSpeedTreeWrapper* pBBMapTrees[2] = { NULL, NULL };
    CSpeedTreeWrapper* pShadowMapTree = NULL;

    for (int i = 0; i < int(m_vBaseTrees.size( )); ++i)
    {
        CSpeedTreeWrapper* pTree = m_vBaseTrees[i];

        // query the textures from RT
        CSpeedTreeRT::SMapBank sMapBank;
        pTree->GetMapBank(sMapBank);

#ifdef SPEEDTREE_PRINT_MAP_BANK
        // report bank contents
        IdvReport("SPT: %s\n", pTree->GetName( ).c_str( ));
        PrintMapBank(sMapBank);
#endif

        // find composite leaf/frond diffuse map filename
        st_string strTextureFilename = IdvNoPath(sMapBank.m_pCompositeMaps[CSpeedTreeRT::TL_DIFFUSE]);
        st_string strFullPath = strTexturePath + strTextureFilename;
        bool bTextureExists = !strTextureFilename.empty( );
        if (bTextureExists)
        {
            if (strCompositeLeafAndFrond[c_nDiffuseLayer].empty( ) || strCompositeLeafAndFrond[c_nDiffuseLayer] == strFullPath)
            {
                strCompositeLeafAndFrond[c_nDiffuseLayer] = strFullPath;
                pLeafMapTree = pTree;
            }
            else
            {
                st_assert(pLeafMapTree);
                IdvWarning("Conflicting diffuse leaf map reported:\n\t[%s] by [%s]\n\t[%s] by [%s]\n",
                    strFullPath.c_str( ), pTree->GetName( ).c_str( ), strCompositeLeafAndFrond[c_nDiffuseLayer].c_str( ), pLeafMapTree->GetName( ).c_str( ));
            }
        }

        // find composite leaf/frond normal map filename
        strTextureFilename = IdvNoPath(sMapBank.m_pCompositeMaps[CSpeedTreeRT::TL_NORMAL]);
        strFullPath = strTexturePath + strTextureFilename;
        bTextureExists = !strTextureFilename.empty( );
        if (bTextureExists)
        {
            if (strCompositeLeafAndFrond[c_nNormalMapLayer].empty( ) || strCompositeLeafAndFrond[c_nNormalMapLayer] == strFullPath)
            {
                strCompositeLeafAndFrond[c_nNormalMapLayer] = strFullPath;
                pLeafMapTree = pTree;
            }
            else
            {
                st_assert(pLeafMapTree);
                IdvWarning("Conflicting normal leaf map reported:\n\t[%s] by [%s]\n\t[%s] by [%s]\n",
                    strFullPath.c_str( ), pTree->GetName( ).c_str( ), strCompositeLeafAndFrond[c_nNormalMapLayer].c_str( ), pLeafMapTree->GetName( ).c_str( ));
            }
        }

        // find composite bb diffuse filename (might be the same as the leaf/frond composite diffuse map filename)
        strTextureFilename = IdvNoPath(sMapBank.m_pBillboardMaps[CSpeedTreeRT::TL_DIFFUSE]);
        strFullPath = strTexturePath + strTextureFilename;
        bTextureExists = !strTextureFilename.empty( );
        if (bTextureExists)
        {
            if (strCompositeBB[c_nDiffuseLayer].empty( ) || strCompositeBB[c_nDiffuseLayer] == strFullPath)
            {
                strCompositeBB[c_nDiffuseLayer] = strFullPath;
                pBBMapTrees[c_nDiffuseLayer] = pTree;
            }
            else
            {
                st_assert(pBBMapTrees[c_nDiffuseLayer]);
                IdvWarning("Conflicting diffuse billboard map reported:\n\t[%s] by [%s]\n\t[%s] by [%s]\n",
                    strFullPath.c_str( ), pTree->GetName( ).c_str( ), strCompositeBB[c_nDiffuseLayer].c_str( ), pBBMapTrees[c_nDiffuseLayer]->GetName( ).c_str( ));
            }
        }

        // find composite bb normal map filename (might be the same as the leaf/frond composite normal map filename)
        strTextureFilename = IdvNoPath(sMapBank.m_pBillboardMaps[CSpeedTreeRT::TL_NORMAL]);
        strFullPath = strTexturePath + strTextureFilename;
        bTextureExists = !strTextureFilename.empty( );
        if (bTextureExists)
        {
            if (strCompositeBB[c_nNormalMapLayer].empty( ) || strCompositeBB[c_nNormalMapLayer] == strFullPath)
            {
                strCompositeBB[c_nNormalMapLayer] = strFullPath;
                pBBMapTrees[c_nNormalMapLayer] = pTree;
            }
            else
            {
                st_assert(pBBMapTrees[c_nNormalMapLayer]);
                IdvWarning("Conflicting normal-map billboard map reported:\n\t[%s] by [%s]\n\t[%s] by [%s]\n",
                    strFullPath.c_str( ), pTree->GetName( ).c_str( ), strCompositeBB[c_nNormalMapLayer].c_str( ), pBBMapTrees[c_nNormalMapLayer]->GetName( ).c_str( ));
            }
        }

        // find self-shadow name
        strTextureFilename = IdvNoPath(sMapBank.m_pSelfShadowMap);
        strFullPath = strTexturePath + strTextureFilename;
        bTextureExists = !strTextureFilename.empty( );
        if (bTextureExists)
        {
            if (strCompositeShadow.empty( ) || strCompositeShadow == strFullPath)
            {
                strCompositeShadow = strFullPath;
                pShadowMapTree = pTree;
            }
            else
            {
                st_assert(pShadowMapTree);
                IdvWarning("Conflicting self-shadow map reported:\n\t[%s] by [%s]\n\t[%s] by [%s]\n",
                    strFullPath.c_str( ), pTree->GetName( ).c_str( ), strCompositeLeafAndFrond[c_nDiffuseLayer].c_str( ), pShadowMapTree->GetName( ).c_str( ));
            }
        }
    }

    if (strCompositeBB[c_nDiffuseLayer].empty( ))
        strCompositeBB[c_nDiffuseLayer] = strCompositeLeafAndFrond[c_nDiffuseLayer];
    if (strCompositeBB[c_nNormalMapLayer].empty( ))
        strCompositeBB[c_nNormalMapLayer] = strCompositeLeafAndFrond[c_nNormalMapLayer];
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::AddInstance

void CSpeedTreeForest::AddInstance(CSpeedTreeInstance* pTree)
{
    // query the bounding box
    float afBoundingBox[6];
    pTree->InstanceOf( )->GetBoundingBox(afBoundingBox);

    const float* pPos = pTree->Pos( );
    AdjustExtents(pPos[0], pPos[1], pPos[2]);
#ifdef SPEEDTREE_UPVECTOR_Y
    AdjustExtents(pPos[0], pPos[1] + afBoundingBox[4], pPos[2]);
#else
    AdjustExtents(pPos[0], pPos[1], pPos[2] + afBoundingBox[5]);
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::BuildBillboardTexcoordsTable

void CSpeedTreeForest::BuildBillboardTexcoordsTable(void)
{
    for (int nBase = 0; nBase < int(m_vBaseTrees.size( )); ++nBase)
    {
        int nCount = m_vBaseTrees[nBase]->GetDrawData( ).m_nNum360Billboards * 4;
        if (nCount > 0)
        {
            int nCopyPoint = int(m_v360TexCoordTable.size( ));
            m_v360TexCoordTable.resize(m_v360TexCoordTable.size( ) + nCount);

            (void) copy(m_vBaseTrees[nBase]->GetDrawData( ).m_pTexCoords360, m_vBaseTrees[nBase]->GetDrawData( ).m_pTexCoords360 + nCount, m_v360TexCoordTable.begin( ) + nCopyPoint);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::VerifyShaderFiles

bool CSpeedTreeForest::VerifyShaderFiles(void) const
{
    // all of these files have to be in place before the shaders will correctly compile
    const st_string strShaders[ ] =
    {
        st_string(c_pSpeedTreeShaderFilename),
        "Billboard.fx",
        "Branch.fx",
        "CompileCommands.fx",
        "Frond.fx",
        "Leaf.fx",
        "SpeedTree.fx",
        "Utility.fx",
        ""
    };

    int nIndex = 0;
    while (!strShaders[nIndex].empty( ))
    {
        const st_string strShaderFilename = m_strShaderPath + strShaders[nIndex];
        if (!IdvFileExists(strShaderFilename))
        {
            IdvError("Cannot locate the shader file [%s]; cannot continue\n", strShaderFilename.c_str( ));
            return false;
        }

        ++nIndex;
    }

    return true;
}


#ifdef SPEEDTREE_DIRECTX9
///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::OnResetDevice

void CSpeedTreeForest::OnResetDevice(void) 
{ 
    m_cEffect.OnResetDevice( ); 
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::OnLostDevice

void CSpeedTreeForest::OnLostDevice(void) 
{ 
    m_cEffect.OnLostDevice( );
}
#endif


st_vector_string* CSpeedTreeResource::m_pSearchPaths = NULL;

////////////////////////////////////////////////////////////
// CSpeedTreeResource::AddSearchPath

void CSpeedTreeResource::AddSearchPath(const st_string& strPath, int nPriority)
{
    if (!m_pSearchPaths)
        m_pSearchPaths = new ("CSpeedTreeResource::st_vector_string") st_vector_string;

    // adjust the search path
#ifdef _XBOX
    const st_string strAppend = "\\";
#else
    const st_string strAppend = "/";
#endif
    st_string strAdjustedPath = strPath;
    if (strPath[strPath.length( ) - 1] != '/' && strPath[strPath.length( ) - 1] != '\\')
        strAdjustedPath += strAppend;

    if (nPriority < 0)
        m_pSearchPaths->insert(m_pSearchPaths->begin( ), strAdjustedPath);
    else
        m_pSearchPaths->push_back(strAdjustedPath);
}


////////////////////////////////////////////////////////////
// CSpeedTreeResource::FindFile

st_string CSpeedTreeResource::FindFile(const st_string& strFilename)
{
    st_string strReturn;

    if (!m_pSearchPaths)
        m_pSearchPaths = new ("CSpeedTreeResource::st_vector_string") st_vector_string;

    int nNumPaths = int(m_pSearchPaths->size( ));
    for (int i = 0; i < nNumPaths; ++i)
    {
        st_string strFullPath = m_pSearchPaths->at(i) + strFilename;
        if (IdvFileExists(strFullPath))
        {
            strReturn = strFullPath;
            break;
        }
    }

    return strReturn;
}


////////////////////////////////////////////////////////////
// CSpeedTreeResource::FreeResources

void CSpeedTreeResource::FreeResources(void)
{
    st_delete<st_vector_string>(m_pSearchPaths, "CSpeedTreeResource::st_vector_string");
}


