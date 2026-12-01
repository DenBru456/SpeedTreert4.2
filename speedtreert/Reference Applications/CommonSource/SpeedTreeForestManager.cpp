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

#ifdef WIN32
#pragma warning (disable : 4702)
#endif
#include "SpeedTreeForestManager.h"
#include "SpeedTreeTimeTracker.h"
#include "IdvFilename.h"
#include "UpVector.h"
#include "IdvAutoCamera.h"
#include "IdvRandom.h"
#ifdef PS3
#include <paths.h>
#endif
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::SConfig::SConfig

CSpeedTreeForestManager::SConfig::SConfig( ) :
    // paths
#ifdef PS3
    m_strShaderPath(SYS_APP_HOME"/Data/Shaders/"),
    m_strResourcePath(SYS_APP_HOME"/Data/Res/"),
#elif _XBOX
    m_strShaderPath("game:\\Shaders\\"),
    m_strResourcePath("game:\\Res\\"),
#else // Windows
    m_strShaderPath("../../Data/Shaders/"),
    m_strResourcePath("../../Data/Res/"),
#endif
    m_bOverlappingForests(false),
    // lighting
    m_fLightScale(1.0f),
    // fog
    m_fFogStart(0.0f),
    m_fFogEnd(5000.0f),
    // size
    m_fAreaWidth(40000.0f),
    m_fAreaHeight(40000.0f),
    m_nNumTrees(350000),
    m_fNearLod(300.0f),
    m_fFarLod(1200.0f),
    m_fVisibility(5000.0f),
    m_fRandomScaleMin(0.7f),
    m_fRandomScaleMax(1.5f),
    // environment
    m_fGroundRepeat(0.01f),
    // display
    m_nWindowWidth(1280),
    m_nWindowHeight(720),
    m_bFullscreen(false),
    m_bForcedResolution(false),
    m_fFieldOfView(40.0f),
    m_bVerbosePrint(false)
{
#ifdef SPEEDTREE_TEST_FOR_FP_EXCEPTIONS
    // enable floating point exceptions if needed
    DWORD FPOld = _controlfp(0, 0);
    DWORD FPNew = FPOld & ~(EM_OVERFLOW | EM_ZERODIVIDE | EM_DENORMAL | EM_INVALID);
    _controlfp(FPNew, MCW_EM);
#endif

    Assign3d(m_afLightDir, 0.577f, 0.577f, 0.577f);

    m_afLightColor[0] = 1.0f;
    m_afLightColor[1] = 1.0f;
    m_afLightColor[2] = 1.0f;

    m_afFogColor[0] = 209.0f / 255.0f;
    m_afFogColor[1] = 235.0f / 255.0f;
    m_afFogColor[2] = 255.0f / 255.0f;

    // default to a single forest file
    m_vForestFiles.resize(1);
#ifdef PS3
    m_vForestFiles[0] = st_string(SYS_APP_HOME"/Data/TreeModels.SubTropic");
#elif _XBOX
    m_vForestFiles[0] = "game:\\TreeModels.SubTropic";
#else // Windows
    m_vForestFiles[0] = "../../Data/TreeModels.SubTropic";
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::CSpeedTreeForestManager

CSpeedTreeForestManager::CSpeedTreeForestManager( ) :
      m_nActiveGroupIndex(0)
    , m_fTime(0.0f)
#ifdef SPEEDTREE_EXTRAS
    , m_bDrawOverlay(false)
    , m_fOverlayZoomFactor(0.95f)
    , m_bDrawGround(true)
#endif
{
    CSpeedTreeResource::AddSearchPath(".", -1);
    CSpeedTreeResource::AddSearchPath(m_sConfig.m_strResourcePath);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::~CSpeedTreeForestManager

CSpeedTreeForestManager::~CSpeedTreeForestManager( )
{
    for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
    {
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            st_delete<CSpeedTreeForest>(m_vForests[nForest][nSubForest], "CSpeedTreeForestManager::CSpeedTreeForest");
    }

    CSpeedTreeResource::FreeResources( );
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::LoadForests

bool CSpeedTreeForestManager::LoadForests(const st_vector_string& vForestPaths)
{
    bool bSuccess = false;

    // map the SPT files into groups that share the same composite maps
    m_vForests.resize(vForestPaths.size( ));
#ifdef SPEEDTREE_EXTRAS
    m_vEnvironments.resize(vForestPaths.size( ));
    m_vOverlayMaps.resize(vForestPaths.size( ));
#endif

    IdvReport("** Loading SPT Files **\n\n");
    for (int nForest = 0; nForest < int(vForestPaths.size( )); ++nForest)
    {
        const st_string& strForestPath = vForestPaths[nForest];

        CSpeedTreeResource::AddSearchPath(strForestPath, -1);

#ifdef SPEEDTREE_TRACK_TIME
        if (vForestPaths.size( ) > 1)
            CSpeedTreeTimeTracker::SetPrefix(IdvNoPath(strForestPath));
#endif

        st_vector_forestp vForestGroup;
        if (IdvStrcmpi(IdvExtension(strForestPath), "stf"))
        {
            bSuccess = PopulateFromStfFile(strForestPath, vForestGroup);
            m_vForests[nForest] = vForestGroup;
        }
        else
        {
            bSuccess = PopulateRandomly(strForestPath, vForestGroup);
            m_vForests[nForest] = vForestGroup;
        }

#ifdef SPEEDTREE_EXTRAS
        if (bSuccess)
        {
            bSuccess = m_vEnvironments[nForest].Init(m_sConfig.m_strShaderPath,
                                                     m_sConfig.m_fFogStart,
                                                     m_sConfig.m_fFogEnd,
                                                     m_sConfig.m_afFogColor,
                                                     m_sConfig.m_fGroundRepeat);
            if (bSuccess)
                bSuccess = m_vOverlayMaps[nForest].Init(m_sConfig.m_strShaderPath);
        }
#endif

        if (!bSuccess)
            break;
    }

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  struct SCompositeMapProfile

struct SCompositeMapProfile
{
    SCompositeMapProfile(const SSpeedTreeType& sTree)
    {
        CSpeedTreeRT cTree;
        if (cTree.LoadTree(sTree.m_strSptFilename.c_str( )))
        {
            // retrieve texture map names
            CSpeedTreeRT::SMapBank sMapBank;
            cTree.GetMapBank(sMapBank);

            // store relevant data
            m_strLeavesAndFrondsMaps[0] = IdvNoPath(sMapBank.m_pCompositeMaps[CSpeedTreeRT::TL_DIFFUSE]);
            m_strLeavesAndFrondsMaps[1] = IdvNoPath(sMapBank.m_pCompositeMaps[CSpeedTreeRT::TL_NORMAL]);
            m_strBillboardMaps[0] = IdvNoPath(sMapBank.m_pBillboardMaps[CSpeedTreeRT::TL_DIFFUSE]);
            m_strBillboardMaps[1] = IdvNoPath(sMapBank.m_pBillboardMaps[CSpeedTreeRT::TL_NORMAL]);
        }
        else
            IdvWarning("Unable to retrieve maps from [%s] - %s\n", sTree.m_strSptFilename.c_str( ), CSpeedTreeRT::GetCurrentError( ));
    }

    bool                    operator<(const SCompositeMapProfile& sRight) const
    {
        if (m_strLeavesAndFrondsMaps[0] < sRight.m_strLeavesAndFrondsMaps[0])
            return true;
        else
        {   
            if (m_strLeavesAndFrondsMaps[1] < sRight.m_strLeavesAndFrondsMaps[1])
                return true;
            else
            {
                if (m_strBillboardMaps[0] < sRight.m_strBillboardMaps[0])
                    return true;
                else
                    return (m_strBillboardMaps[1] < sRight.m_strBillboardMaps[1]);
            }
        }
    }

    st_string               m_strLeavesAndFrondsMaps[2];
    st_string               m_strBillboardMaps[2];
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define map<SCompositeMapProfile, st_vector_string>
DefineAllocator(st_allocator_profilemap);
typedef std::map<SCompositeMapProfile, st_vector_treetype, std::less<SCompositeMapProfile>, st_allocator_profilemap<std::pair<SCompositeMapProfile, st_vector_treetype> > > st_profile_map;


///////////////////////////////////////////////////////////////////////  
//  BuildProfileMap

static void BuildProfileMap(const st_vector_treetype& vBaseTrees, st_profile_map& mMap)
{
    // we need to control exactly what's in the map
    mMap.clear( );

    // run through each SPT filename, adding it to the map based on the composite maps it requests
    int nNumTrees = int(vBaseTrees.size( ));
    for (int i = 0; i < nNumTrees; ++i)
    {
        SCompositeMapProfile sProfile(vBaseTrees[i]);
        mMap[sProfile].push_back(vBaseTrees[i]);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::PopulateRandomly

bool CSpeedTreeForestManager::PopulateRandomly(const st_string& strForestPath, st_vector_forestp& vSubForests)
{
    bool bSuccess = false;

    // compile a list of SPT files so that we can break them up by composite map usage
    st_vector_string vSptFilenames;
    IdvScanFolder(strForestPath, "spt", false, vSptFilenames);

    // build a vector of SSpeedTreeTypes which BuildProfileMap expects
    st_vector_treetype vTreeTypes(vSptFilenames.size( ));
    for (int i = 0; i < int(vSptFilenames.size( )); ++i)
        vTreeTypes[i].m_strSptFilename = vSptFilenames[i];

    // build the map of composite map usage
    st_profile_map mMap;
    BuildProfileMap(vTreeTypes, mMap);

    if (mMap.empty( ))
    {
        IdvError("No trees loaded, cannot populate forest randomly\n");
        return false;
    }

    // create a forest for each group of trees that share the same map
    for (st_profile_map::iterator iMap = mMap.begin( ); iMap != mMap.end( ); ++iMap)
    {
        // create the forest
        CSpeedTreeForest* pForest = new ("CSpeedTreeForestManager::CSpeedTreeForest") CSpeedTreeForest;
        vSubForests.push_back(pForest);

        // pass in option set mostly from the command-line
        SetForestPreferences(pForest);

        // create the base trees
        int nNumLocalBaseTrees = int(iMap->second.size( ));
        st_assert(nNumLocalBaseTrees > 0);
        st_vector_treetype vLocalBases(nNumLocalBaseTrees);
        for (int nMapEntry = 0; nMapEntry < nNumLocalBaseTrees; ++nMapEntry)
            vLocalBases[nMapEntry].m_strSptFilename = iMap->second.at(nMapEntry).m_strSptFilename;

        // create the random instances
        float afExtents[6];
        Assign3d(afExtents + 0, -0.5f * m_sConfig.m_fAreaWidth, -0.5f * m_sConfig.m_fAreaHeight, 0.0f);
        Assign3d(afExtents + 3, 0.5f * m_sConfig.m_fAreaWidth, 0.5f * m_sConfig.m_fAreaHeight, 0.0f);

        st_vector_vector_treeinstance vLocalInstances(nNumLocalBaseTrees);
        int nNumInstances = int(m_sConfig.m_nNumTrees * (nNumLocalBaseTrees / float(vSptFilenames.size( ))));
        for (int i = 0; i < nNumInstances; ++i)
        {
            SSpeedTreeInstance sInstance;

            sInstance.m_nBaseIndex = IdvRandom(0, nNumLocalBaseTrees - 1);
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
            sInstance.m_fScale = IdvRandom(m_sConfig.m_fRandomScaleMin, m_sConfig.m_fRandomScaleMax);

            vLocalInstances[sInstance.m_nBaseIndex].push_back(sInstance);
        }

        // set LOD
        pForest->SetLodDistances(m_sConfig.m_fNearLod, m_sConfig.m_fFarLod);

        bSuccess = pForest->PopulateManually(vLocalBases, vLocalInstances);
        if (!bSuccess)
            break;
    }

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::PopulateFromStfFile

bool CSpeedTreeForestManager::PopulateFromStfFile(const st_string& strStfFilename, st_vector_forestp& vSubForests)
{
    bool bSuccess = false;

    // parse the STF file
    CSpeedTreeStfParser cParser;
    if (cParser.Parse(strStfFilename.c_str( )))
    {
        // compile a list of SPT files so that we can break them up by composite map usage
        st_vector_string vSptFilenames;
        for (int i = 0; i < int(cParser.GetTreeTypes( ).size( )); ++i)
            vSptFilenames.push_back(cParser.GetTreeTypes( )[i].m_strSptFilename);

        // build the map of composite map usage
        const st_vector_treetype& vAllBases = cParser.GetTreeTypes( );
        st_profile_map mMap;
        BuildProfileMap(vAllBases, mMap);

        // create a forest for each group of trees that share the same map
        const st_vector_vector_treeinstance& vAllInstances = cParser.GetTreeInstances( );
        for (st_profile_map::iterator iMap = mMap.begin( ); iMap != mMap.end( ); ++iMap)
        {
            CSpeedTreeForest* pForest = new ("CSpeedTreeForestManager::CSpeedTreeForest") CSpeedTreeForest;
            vSubForests.push_back(pForest);
            SetForestPreferences(pForest); // mostly set via command-line options

            // need to determine which types and instances from the STF file go in which forest
            st_vector_treetype vLocalBases;
            st_vector_vector_treeinstance vLocalInstances;
            for (int nMapEntry = 0; nMapEntry < int(iMap->second.size( )); ++nMapEntry)
            {
                for (int nStfBase = 0; nStfBase < int(vAllBases.size( )); ++nStfBase)
                {
                    if (iMap->second[nMapEntry].m_nUniqueId == vAllBases[nStfBase].m_nUniqueId)
                    {
                        vLocalBases.push_back(vAllBases[nStfBase]);
                        vLocalInstances.push_back(vAllInstances[nStfBase]);
                    }
                }
            }

            // set LOD
            pForest->SetLodDistances(m_sConfig.m_fNearLod, m_sConfig.m_fFarLod);

            // then populate manually
            bSuccess = pForest->PopulateManually(vLocalBases, vLocalInstances);
        }
    }
    else
        IdvError("Failed to parse STF file [%s]\n", strStfFilename.c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::PopulateManually

bool CSpeedTreeForestManager::PopulateManually(const st_vector_treetype& vTreeTypes, const st_vector_vector_treeinstance& vTreeInstances)
{
    bool bSuccess = false;

    // just loading one forest, but it may have several subforests
    m_vForests.resize(1);
    m_vForests[0] = st_vector_forestp( );
#ifdef SPEEDTREE_EXTRAS
    m_vEnvironments.resize(1);
    m_vEnvironments[0] = CEnvironment( );
    m_vOverlayMaps.resize(1);
    m_vOverlayMaps[0] = CMapOverlay( );
#endif
    st_vector_forestp& vSubForests = m_vForests[0];

    // add the SPT file locations to the search path
    for (int i = 0; i < int(vTreeTypes.size( )); ++i)
        CSpeedTreeResource::AddSearchPath(IdvPath(vTreeTypes[i].m_strSptFilename), -1);

    // build the map of composite map usage
    st_profile_map mMap;
    BuildProfileMap(vTreeTypes, mMap);
 
    // create a forest for each group of trees that share the same map
    for (st_profile_map::iterator iMap = mMap.begin( ); iMap != mMap.end( ); ++iMap)
    {
        CSpeedTreeForest* pForest = new ("CSpeedTreeForestManager::CSpeedTreeForest") CSpeedTreeForest;
        vSubForests.push_back(pForest);
        SetForestPreferences(pForest); // mostly set via command-line options

        // need to determine which types and instances from the STF file go in which forest
        st_vector_treetype vLocalBases;
        st_vector_vector_treeinstance vLocalInstances;
        for (int nMapEntry = 0; nMapEntry < int(iMap->second.size( )); ++nMapEntry)
        {
            for (int nBaseIndex = 0; nBaseIndex < int(vTreeTypes.size( )); ++nBaseIndex)
            {
                if (iMap->second[nMapEntry].m_nUniqueId == vTreeTypes[nBaseIndex].m_nUniqueId)
                {
                    vLocalBases.push_back(vTreeTypes[nBaseIndex]);
                    vLocalInstances.push_back(vTreeInstances[nBaseIndex]);
                }
            }
        }

        // set LOD
        pForest->SetLodDistances(m_sConfig.m_fNearLod, m_sConfig.m_fFarLod);

        // then populate manually
        bSuccess = pForest->PopulateManually(vLocalBases, vLocalInstances);
    }
    
#ifdef SPEEDTREE_EXTRAS
    if (bSuccess)
    {
        (void) m_vEnvironments[0].Init(m_sConfig.m_strShaderPath,
                                             m_sConfig.m_fFogStart,
                                             m_sConfig.m_fFogEnd,
                                             m_sConfig.m_afFogColor,
                                             m_sConfig.m_fGroundRepeat);
        (void) m_vOverlayMaps[0].Init(m_sConfig.m_strShaderPath);
    }
#endif

    return bSuccess;
}

///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::GetCameraInfo

void CSpeedTreeForestManager::GetCameraInfo(idv::Region& cForestExtents, idv::Vec3& cStartPos, float& fSpeedScale) const
{
    // query the extents for all forests
    float afExtents[6];
    GetExtents(afExtents, -1);
    cForestExtents.m_cMin.Set(afExtents[0], afExtents[1], afExtents[2]);
    cForestExtents.m_cMax.Set(afExtents[3], afExtents[4], afExtents[5]);

    // compute the camera starting point (basically the forest center)
#ifdef SPEEDTREE_UPVECTOR_Y
    cStartPos.Set(0.5f * (afExtents[0] + afExtents[3]), 0.25f * (afExtents[1] + afExtents[4]), 0.5f * (afExtents[2] + afExtents[5]));
#else
    cStartPos.Set(0.5f * (afExtents[0] + afExtents[3]), 0.5f * (afExtents[1] + afExtents[4]), 0.25f * (afExtents[2] + afExtents[5]));
#endif

    // set reasonable navigation speed based on scene size (height)
#ifdef SPEEDTREE_UPVECTOR_Y
    float fLongestExtent = afExtents[4] - afExtents[1]; 
#else
    float fLongestExtent = afExtents[5] - afExtents[2]; 
#endif
    fSpeedScale = fLongestExtent / 500.0f;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::SetProjection

void CSpeedTreeForestManager::SetProjection(float fAspectRatio, unsigned int uiScreenWidth, unsigned int uiScreenHeight)
{
    m_sConfig.m_nWindowWidth = uiScreenWidth;
    m_sConfig.m_nWindowHeight = uiScreenHeight;

    // set the projection
    for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            m_vForests[nForest][nSubForest]->SetProjection(fAspectRatio, m_sConfig.m_fFieldOfView, m_sConfig.m_fVisibility);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::Advance

void CSpeedTreeForestManager::Advance(float fTime)
{
    m_fTime = fTime;
    CSpeedTreeRT::SetTime(fTime);

    if (m_sConfig.m_bOverlappingForests)
    {
        for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
            for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
                m_vForests[nForest][nSubForest]->Advance(fTime, nForest == 0 && nSubForest == 0);
    }
    else
    {
        for (int nSubForest = 0; nSubForest < int(m_vForests[m_nActiveGroupIndex].size( )); ++nSubForest)
            m_vForests[m_nActiveGroupIndex][nSubForest]->Advance(fTime, nSubForest == 0);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::Draw

void CSpeedTreeForestManager::Draw(unsigned long ulRenderBitVector)
{
    // draw forest(s)
    if (m_sConfig.m_bOverlappingForests)
    {
        for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
        {
            for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            {
                CSpeedTreeForest* pForest = m_vForests[nForest][nSubForest];

                if (pForest->IsVisible( ))
                    pForest->Draw(ulRenderBitVector);
            }
        }
    }
    else
    {
        for (int nSubForest = 0; nSubForest < int(m_vForests[m_nActiveGroupIndex].size( )); ++nSubForest)
        {
            CSpeedTreeForest* pForest = m_vForests[m_nActiveGroupIndex][nSubForest];

            if (pForest->IsVisible( ))
                pForest->Draw(ulRenderBitVector);
        }
    }

    // draw non-forest items ("extras")
#ifdef SPEEDTREE_EXTRAS

    if (m_nActiveGroupIndex > -1 && 
        m_nActiveGroupIndex < int(m_vEnvironments.size( )) &&
        !m_vForests[m_nActiveGroupIndex].empty( ))
    {
        // which environment to render?
        CEnvironment& cEnv = m_vEnvironments[m_nActiveGroupIndex];

#ifdef SPEEDTREE_WORLD_TRANSLATE
        cEnv.AdjustModelviewMatrix(m_afCameraPos, m_afLastProjectionMatrix, m_afLastModelviewMatrix);
#endif

        if (m_bDrawGround)
        {
            // query extents of this forests (composed of its subforests)
            float afFrustumExtents[6];
            m_vForests[m_nActiveGroupIndex][0]->GetFrustumExtents(afFrustumExtents);

            // render one ground to cover all of the forests/subforests
            cEnv.DrawGround(afFrustumExtents);
        }

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        // render one set of wind icons, shared by all forests/subforests
        if (!m_vForests[m_nActiveGroupIndex].empty( ))
        {
            st_vector_windsource vSources;
            m_vForests[m_nActiveGroupIndex][0]->GetLocalWindSources(vSources);
            cEnv.DrawWindIcons(m_fTime, vSources, m_afLastModelviewMatrix);
        }
#endif

        // render overlay 
        if (m_bDrawOverlay)
        {
            float afAllForestsExtents[6];
            GetExtents(afAllForestsExtents);

            m_vOverlayMaps[m_nActiveGroupIndex].Draw(m_vForests[m_nActiveGroupIndex], 
                                                     ulRenderBitVector,
                                                     afAllForestsExtents, 
                                                     m_fOverlayZoomFactor,
                                                     m_sConfig.m_nWindowWidth, 
                                                     m_sConfig.m_nWindowHeight);
        }
    }
#endif // SPEEDTREE_EXTRAS
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::UpdateCamera

void CSpeedTreeForestManager::UpdateCamera(const float afCameraPos[3], const float afProjectionMatrix[16], const float afModelviewMatrix[16], bool bOverride)
{
#if defined(SPEEDTREE_EXTRAS) || defined(SPEEDTREE_WORLD_TRANSLATE)
    memcpy(m_afCameraPos, afCameraPos, 3 * sizeof(float));
    memcpy(m_afLastModelviewMatrix, afModelviewMatrix, 16 * sizeof(float));
    memcpy(m_afLastProjectionMatrix, afProjectionMatrix, 16 * sizeof(float));
#endif

    if (m_sConfig.m_bOverlappingForests)
    {
        for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
            for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
                m_vForests[nForest][nSubForest]->UpdateCamera(afCameraPos, afProjectionMatrix, afModelviewMatrix, bOverride);
    }
    else
    {
        for (int nSubForest = 0; nSubForest < int(m_vForests[m_nActiveGroupIndex].size( )); ++nSubForest)
            m_vForests[m_nActiveGroupIndex][nSubForest]->UpdateCamera(afCameraPos, afProjectionMatrix, afModelviewMatrix, bOverride);
    }
}


#ifdef SPEEDTREE_EXTRAS

///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::OverlayZoom

void CSpeedTreeForestManager::OverlayZoom(float fZoomFactor)
{
    if (fZoomFactor < 0.0f)
        m_fOverlayZoomFactor /= -fZoomFactor;
    else
        m_fOverlayZoomFactor *= fZoomFactor;

    m_fOverlayZoomFactor = st_max(0.05f, m_fOverlayZoomFactor);
}

#endif //  SPEEDTREE_EXTRAS


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::ActiveForests

int CSpeedTreeForestManager::ActiveForests(st_vector_forestp& vActiveForests)
{
    vActiveForests.clear( );

    if (m_sConfig.m_bOverlappingForests)
    {
        for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
            for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            {
                CSpeedTreeForest* pForest = m_vForests[nForest][nSubForest];
                //if (pForest->IsVisible( ))
                vActiveForests.push_back(pForest);
            }
    }
    else
    {
        assert(m_nActiveGroupIndex > -1 && m_nActiveGroupIndex < int(m_vForests.size( )));
        for (int nSubForest = 0; nSubForest < int(m_vForests[m_nActiveGroupIndex].size( )); ++nSubForest)
        {
            CSpeedTreeForest* pForest = m_vForests[m_nActiveGroupIndex][nSubForest];
            //if (pForest->IsVisible( ))
            vActiveForests.push_back(pForest);
        }
    }

    return int(vActiveForests.size( ));
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::ToggleVisibility

void CSpeedTreeForestManager::ToggleVisibility(int nForestGroupIndex)
{
    if (nForestGroupIndex > -1 && nForestGroupIndex < int(m_vForests.size( )))
    {
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForestGroupIndex].size( )); ++nSubForest)
            m_vForests[nForestGroupIndex][nSubForest]->ToggleVisibility( );
    }
    else
        IdvWarning("CSpeedTreeForestManager::SetVisibility, index %d out of expected range [%d, %d]\n",
        nForestGroupIndex, 0, nForestGroupIndex - 1);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::SetActiveGroupIndex

void CSpeedTreeForestManager::SetActiveGroupIndex(int nIndex)
{
    if (nIndex > -1 && nIndex < int(m_vForests.size( )))
    {
        m_nActiveGroupIndex = nIndex;
    }
    else
        IdvWarning("CSpeedTreeForestManager::SetActiveGroupIndex, index %d out of expected range [%d, %d]\n",
        nIndex, 0, nIndex - 1);
}


#ifdef SPEEDTREE_DIRECTX9

///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::OnResetDevice

void CSpeedTreeForestManager::OnResetDevice(void)
{
    for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
    {
        // sub-forests
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            m_vForests[nForest][nSubForest]->OnResetDevice( );

#ifdef SPEEDTREE_EXTRAS
        m_vEnvironments[nForest].OnResetDevice( );
        m_vOverlayMaps[nForest].OnResetDevice( );
#endif
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::OnLostDevice

void CSpeedTreeForestManager::OnLostDevice(void)
{
    for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
    {
        // sub-forests
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            m_vForests[nForest][nSubForest]->OnLostDevice( );

#ifdef SPEEDTREE_EXTRAS
        m_vEnvironments[nForest].OnLostDevice( );
        m_vOverlayMaps[nForest].OnLostDevice( );
#endif
    }
}

#endif // SPEEDTREE_DIRECTX9


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::GetExtents
//
//  A nForestIndex value of -1 means to get the extents for all forests together

void CSpeedTreeForestManager::GetExtents(float afExtents[6], int nForestIndex) const
{
    const int c_nNumForests = int(m_vForests.size( ));
    if (nForestIndex >= -1 && nForestIndex < c_nNumForests)
    {
        int nStart = (nForestIndex == -1) ? 0 : nForestIndex;
        int nEnd = (nForestIndex == -1) ? c_nNumForests - 1 : nForestIndex;

        if (!m_vForests[nStart].empty( ))
        {
            // init extents
            memcpy(afExtents, m_vForests[nStart][0]->Extents( ), 6 * sizeof(float));

            // run through each forest and then each subforest
            for (int i = nStart; i <= nEnd; ++i)
            {
                for (int nSubForest = 0; nSubForest < int(m_vForests[i].size( )); ++nSubForest)
                {
                    const float* pLocalExtents = m_vForests[i][nSubForest]->Extents( );

                    afExtents[0] = st_min(afExtents[0], pLocalExtents[0]);
                    afExtents[1] = st_min(afExtents[1], pLocalExtents[1]);
                    afExtents[2] = st_min(afExtents[2], pLocalExtents[2]);
                    afExtents[3] = st_max(afExtents[3], pLocalExtents[3]);
                    afExtents[4] = st_max(afExtents[4], pLocalExtents[4]);
                    afExtents[5] = st_max(afExtents[5], pLocalExtents[5]);
                }
            }
        }
    }
    else
        IdvWarning("CSpeedTreeForestManager::GetExtents, index %d out of expected range [%d, %d]\n", nForestIndex, -1, c_nNumForests - 1);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::PrintConfig

void CSpeedTreeForestManager::PrintConfig(void) const
{
    const float c_fFeetToMeters = 0.3048f;
    const float c_fFeetPerMile = 5280.0f;
    const float c_fMileToKilometer = 1.60934f;

    IdvReport("\n** Forest Statistics **\n");
    if (!m_sConfig.m_vForestFiles.empty( ))
    {
        int nNumForests = int(m_vForests.size( ));
        for (int nForest = 0; nForest < nNumForests; ++nForest)
        {
            IdvReport("\n           Folder %d: [%s]\n", nForest, m_sConfig.m_vForestFiles[nForest].c_str( ));

            int nBaseTreesSum = 0;
            int nInstanceSum = 0;
            int nNumSubForests = int(m_vForests[nForest].size( ));
            for (int i = 0; i < nNumSubForests; ++i)
            {
                nBaseTreesSum += m_vForests[nForest][i]->NumBaseTrees( );
                nInstanceSum += int(m_vForests[nForest][i]->GetAllTrees( ).size( ));
            }

            IdvReport("     SPT File Count: %d\n", nBaseTreesSum);
            IdvReport("   Total Tree Count: %d\n", nInstanceSum);
            if (m_sConfig.m_bVerbosePrint)
                IdvReport("  Forest Dimensions: %g ft X %g ft (%g m X %g m)\n",
                    m_sConfig.m_fAreaWidth, m_sConfig.m_fAreaHeight, m_sConfig.m_fAreaWidth * c_fFeetToMeters, m_sConfig.m_fAreaHeight * c_fFeetToMeters);
            float fAreaInMiles = m_sConfig.m_fAreaWidth * m_sConfig.m_fAreaHeight / (c_fFeetPerMile * c_fFeetPerMile);
            IdvReport("        Forest Area: %g sq miles (%g sq km)\n", fAreaInMiles, c_fMileToKilometer * c_fMileToKilometer * fAreaInMiles);
            IdvReport("         Visibility: %g miles (%g km)\n", 
                m_sConfig.m_fVisibility / c_fFeetPerMile, c_fMileToKilometer * m_sConfig.m_fVisibility / c_fFeetPerMile);
            float fDensityPerSquareMile = float(nInstanceSum) / fAreaInMiles;
            if (m_sConfig.m_bVerbosePrint)
                IdvReport("       Tree Density: %g trees/sq mile (%g per sq km)\n", 
                    fDensityPerSquareMile, fDensityPerSquareMile / c_fMileToKilometer / c_fMileToKilometer);
        }
    }
    else
    {
        IdvError("CSpeedTreeForestManager::PrintConfig(), m_vForestFiles should not be empty.\n");
    }

    
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::PrintSpeedTreeModels

void CSpeedTreeForestManager::PrintSpeedTreeModels(bool bVerbose) const
{
    IdvReport("\n** SpeedTree Models (*.spt Files) **\n");

    for (int nForest = 0; nForest < int(m_vForests.size( )); ++nForest)
    {
        IdvReport("\n  Folder %d: [%s]\n", nForest, m_sConfig.m_vForestFiles[nForest].c_str( ));
        for (int nSubForest = 0; nSubForest < int(m_vForests[nForest].size( )); ++nSubForest)
            m_vForests[nForest][nSubForest]->PrintSpeedTreeModels(bVerbose);
    }

    if (!bVerbose)
        IdvReport(" \n");
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForestManager::SetForestPreferences

void CSpeedTreeForestManager::SetForestPreferences(CSpeedTreeForest* pForest) const
{
    // set shader file, based on path of this exe
    if (IdvIsAbsolutePath(m_sConfig.m_strShaderPath))
        pForest->SetShaderPath(m_sConfig.m_strShaderPath);
    else if (!m_sConfig.m_strExePath.empty( ))
        pForest->SetShaderPath(m_sConfig.m_strExePath + "/" + m_sConfig.m_strShaderPath + "/");
    else
        pForest->SetShaderPath(m_sConfig.m_strShaderPath + "/");

    // fog
    pForest->SetFogParams(m_sConfig.m_fFogStart, m_sConfig.m_fFogEnd, m_sConfig.m_afFogColor);

    // ground
    pForest->SetGroundRepeat(m_sConfig.m_fGroundRepeat);

    // lighting
    idv::Vec3 cLightDir(m_sConfig.m_afLightDir);
    cLightDir.Normalize( );
    pForest->SetLighting(cLightDir, m_sConfig.m_afLightColor, m_sConfig.m_fLightScale);
}
