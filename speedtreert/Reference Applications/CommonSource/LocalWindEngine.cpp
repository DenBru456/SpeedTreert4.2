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

#include "LocalWindEngine.h"


#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
#ifdef WIN32
#pragma warning (disable : 4702)
#endif
#include "SpeedTreeCullEngine.h"
#include "IdvTimer.h"
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Constants

const float c_fMinDistance = 0.1f;              // used to cap distance so we don't divide by zero
const float c_fMinLocalWindInfluence = 0.0f;    // local wind source won't be computed if influence falls below this value;1
                                                // too high of a value will result in a noticeable twitch when a source comes
                                                // in and out of influence.
const float c_fGlobalWindBlendValue = 1.0f;     // initial weight/influence value to use for global wind in call to CSpeedWind::BlendParameters()


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::CLocalWindEngine

CLocalWindEngine::CLocalWindEngine( ) :
    m_fTime(0.0f)
{
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::~CLocalWindEngine

CLocalWindEngine::~CLocalWindEngine( )
{
    // delete SLocalWindSource objects stored in the map
    for (st_map_localwind::iterator iMap = m_mWindMap.begin( ); iMap != m_mWindMap.end( ); ++iMap)
    {
        SWindEffect* pWindEffect = iMap->first;
        st_delete<SWindEffect>(pWindEffect, "CLocalWindEngine::SWindEffect");
    }

    // delete SLocalWindSource objects stored in the list
    for (st_list_windeffect::iterator iList = m_lSpareWindEffects.begin( ); iList != m_lSpareWindEffects.end( ); ++iList)
    {
        SWindEffect* pWindEffect = *iList;
        st_delete<SWindEffect>(pWindEffect, "CLocalWindEngine::SWindEffect");
    }

    // delete speedwind cache
    for (st_map_wind_cache::iterator iMap = m_mSpeedWindCache.begin( ); iMap != m_mSpeedWindCache.end( ); ++iMap)
    {
        CSpeedWind* pSpeedWind = iMap->second;
        st_delete<CSpeedWind>(pSpeedWind, "CLocalWindEngine::CSpeedWind");
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::GetInstanceLocalWindObject
//
//  To minimize allocations made at runtime, a map and list are used in conjunction to
//  track a small set of already-allocated SWindEffect objects that can be assigned to
//  tree instances as needed.

SWindEffect* CLocalWindEngine::GetInstanceLocalWindObject(CSpeedTreeInstance* pTree)
{
    // sanity tests
    st_assert(pTree);
    st_assert(pTree->InstanceOf( ));
    st_assert(pTree->InstanceOf( )->GetGeneralWind( ));

    // if this tree already has a local wind object assigned to it, just use that one
    SWindEffect* pLocalWind = pTree->GetLocalWind( );
    if (!pLocalWind)
    {
        // try the list of available speedwinds
        if (!m_lSpareWindEffects.empty( ))
        {
            pLocalWind = m_lSpareWindEffects.front( );
            m_lSpareWindEffects.pop_front( );
        }
        // none available so allocate another, to be stored for later reuse
        else
            pLocalWind = NewWindEffect( );

        // add the wind/instance mapping
        st_assert(pLocalWind);
        m_mWindMap[pLocalWind] = pTree;

        // assign this new local wind to the tree instance
        pTree->SetLocalWind(pLocalWind);
    }

    return pLocalWind;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::ComputeInstace
//
//  Computes the influence of all applicable local wind sources on a single tree
//  instance.  Global wind is also taken into account.  If the influence of a local
//  source doesn't cross c_fMinLocalWindInfluence, it won't be computed

void CLocalWindEngine::ComputeInstance(CSpeedTreeInstance* pTree, float fGlobalWindStrength)
{
    // todo
    st_unreferenced_parameter(fGlobalWindStrength);

    // sanity tests
    st_assert(pTree);
    st_assert(pTree->InstanceOf( ));

    // queries
    const float* pTreePos = pTree->Pos( );
    SWindEffect* pWindEffect = GetInstanceLocalWindObject(pTree);
    st_assert(pWindEffect);

    // start setting up data to pass into CSpeedWind::BlendParameters
    st_vector_speedwindcp vWinds;
    st_vector_float vWeights;

    // add general wind & strength
    CSpeedWind* pGeneralWind = pTree->InstanceOf( )->GetGeneralWind( );
    st_assert(pGeneralWind);
    vWinds.push_back(pGeneralWind);
    vWeights.push_back(c_fGlobalWindBlendValue);

    float fMasterBlend = 1.0f; // used to blend last active local source into global source (avoid single-frame twitch);
                               // 0.0f means no active blending; may reach up to 1.0 for a full blend into global wind
    float fMasterDir = 0.0f;
    CLocalWindSource* pLastActiveSource = NULL; // used to sync m_cBlendedWind with just-activated local wind source (avoids single-frame twitch)
    int nNumSources = int(m_vSources.size( )); // avoid multiple queries

    int nSource = 0;
    int nTotalActivePoints = 1; // include global
    int nNumActiveSources = 1; // include global
    float fTotalInfluence = 0.0f;

    while (nSource < nNumSources)
    {
        CSpeedWind* pWindCacheEntry = m_vSources[nSource]->m_pWindCacheEntry;
        st_assert(pWindCacheEntry);

        // setup tracking variables
        idv::Vec3 vAggregateEffect;
        int nActivePoints = 0;

        // compute the cumulative effect of possibly multiple sources, all operating with the same SpeedWind profile;
        // this loop assumes that m_vSources is ordered by profile which is done in SetSources() with a sort
        do 
        {
            CLocalWindSource* pSource = m_vSources[nSource];

            // is this local source active?
            if (pSource->m_bActive || pSource->m_fBlendValue != c_fWindBlendOff)
            {
                idv::Vec3 vSourcePos = pSource->Position( );
                vSourcePos[2] += pSource->VerticalOffset( );

                const float fStrength = pSource->Strength( );

                // compute the distance between the source and tree (use 3/4 of tree height for 3D effect -- short trees won't be affected
                // by high sources and high trees won't be affected by low sources)
#ifdef SPEEDTREE_UPVECTOR_Y
                float fDistance = idv::Vec3(pTreePos[0], pTree->UpAxisCenter( ) * 1.5f, pTreePos[2]).DistanceSquared(idv::Vec3(vSourcePos[0], vSourcePos[1], vSourcePos[2]));
#else
                float fDistance = idv::Vec3(pTreePos[0], pTreePos[1], pTree->UpAxisCenter( ) * 1.5f).DistanceSquared(idv::Vec3(vSourcePos[0], vSourcePos[1], vSourcePos[2]));
#endif
                // establish the influence curve (note that DistanceSquared() was used above, not Distance())
                fDistance = powf(fDistance, pSource->m_fInfluenceExponent);

                // compute strength as 1.0 / Distance, but take care not to divide by zero
                float fInfluence = fStrength / st_max(fDistance, c_fMinDistance);

                // minimum influence must be met before extra computation is warranted
                //if (fInfluence > c_fMinLocalWindInfluence)
                {
                    // compute direction of local source wrt/ tree instance
#ifdef SPEEDTREE_UPVECTOR_Y
                    idv::Vec3 vWindDir(pTreePos[0] - vSourcePos[0], pTree->UpAxisCenter( ) * 1.5f - vSourcePos[1], pTreePos[2] - vSourcePos[2]);
                    vWindDir[1] *= 0.5f; // dampen the effect of the "over the pole" scalar in SpeedWind
#else
                    idv::Vec3 vWindDir(pTreePos[0] - vSourcePos[0], pTreePos[1] - vSourcePos[1], pTree->UpAxisCenter( ) * 1.5f - vSourcePos[2]);
                    vWindDir[2] *= 0.5f; // dampen the effect of the "over the pole" scalar in SpeedWind
#endif
                    
                    vWindDir.Normalize( );

                    // contribute to overall vector with weighted value
                    if (pSource->m_fBlendValue > -1.0f)
                        fInfluence *= (1.0f - pSource->m_fBlendValue);
                    fInfluence = st_min(1.0f, fInfluence);

                    vAggregateEffect += vWindDir * fInfluence;

                    // compute masterblend
                    if (pSource->m_fBlendValue < fMasterBlend)
                    {
                        fMasterBlend = pSource->m_fBlendValue;
                        fMasterDir = pSource->m_fBlendDir;
                    }

                    pLastActiveSource = pSource;
                    ++nTotalActivePoints;
                    ++nActivePoints;
                }
            }

            ++nSource;
        } 
        while (nSource < nNumSources && pWindCacheEntry == m_vSources[nSource]->m_pWindCacheEntry);

        if (nActivePoints > 0)
        {
            // update the local wind source's SpeedWind object to reflect the local influence
            float fInfluence = vAggregateEffect.MagnitudeSquared( );
            if (fInfluence > 0.0f)
            {
                fInfluence = idv::_idv_sqrt1(fInfluence);
                vAggregateEffect /= fInfluence;
            }

            fInfluence = st_min(fInfluence, 1.0f);

            pWindCacheEntry->SetWindStrengthAndDirection(1.0f, vAggregateEffect[0], vAggregateEffect[1], vAggregateEffect[2]);
            pWindCacheEntry->Advance(m_fTime);

            // remember this source so that it can be synced later if warranted
            ++nNumActiveSources;

            // add to vectors passed into CSpeedWind::BlendParameters
            vWinds.push_back(pWindCacheEntry);
            vWeights.push_back(fInfluence);

            fTotalInfluence += fInfluence;
        }
    }

    // only compute if something other than the global source is active
    if (nNumActiveSources > 1)
    {
        // synchronize the blended wind object to the general wind so that it won't twitch 
        // when it gradually transitions away from the global wind
        if (nTotalActivePoints == 2 && pLastActiveSource->m_bJustActivated)
            pWindEffect->m_cBlendedWind = *pGeneralWind;

        // lower the global wind influence as the local influence grows
        vWeights[0] = c_fGlobalWindBlendValue - 2.0f * fTotalInfluence;
        vWeights[0] = st_max(0.0f, vWeights[0]); // don't let it dip below 0.0f

        // blend the N sources together and advance in time
        pWindEffect->m_cBlendedWind.BlendParameters(&vWinds[0], &vWeights[0], nNumActiveSources);
        pWindEffect->m_cBlendedWind.Advance(m_fTime);

        if ((fMasterBlend > 0.0f && fMasterDir == 1.0f) || 
            (pWindEffect->m_bReturningToGlobal && fMasterBlend > -1.0f))
        {
            pWindEffect->m_bReturningToGlobal = true;
            pWindEffect->m_cMasterBlend.InterpolateCurrent(&pWindEffect->m_cBlendedWind, pGeneralWind, fMasterBlend);
            pWindEffect->ExtractShaderConstants(&pWindEffect->m_cMasterBlend);

            if (fMasterBlend >= 1.0f)
                pWindEffect->m_bReturningToGlobal = false;
        }
        else 
        {
            pWindEffect->m_bReturningToGlobal = false;
            pWindEffect->ExtractShaderConstants( );
        }
    }
    else
        pWindEffect->m_bReturningToGlobal = false;
}


///////////////////////////////////////////////////////////////////////  
//  CSortBySpeedWindPtr

class CSortBySpeedWindPtr
{
public:
    bool operator( )(const CLocalWindSource* pLeft, const CLocalWindSource* pRight)
    {
        return (pLeft->m_pWindCacheEntry < pRight->m_pWindCacheEntry);
    }
};


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::SetSources

void CLocalWindEngine::SetSources(const st_vector_windsource& vSources)
{
    m_vSourcesUnsorted = vSources;

    m_vSources = vSources;
    sort(m_vSources.begin( ), m_vSources.end( ), CSortBySpeedWindPtr( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::Compute

float CLocalWindEngine::Compute(CSpeedTreeCullEngine* pCullEngine, int nNumBaseTrees, float fTime, bool bAdvanceSources)
{
    CIdvTimer cTimer;
    cTimer.Start( );

    m_fTime = fTime;

    // run through all of the 3D trees in the scene by running through all 3D instances of each base tree
    if (bAdvanceSources)
        AdvanceWindSources( );
    if (AnySourcesAreActive( ))
    {
        for (int nBaseIndex = 0; nBaseIndex < nNumBaseTrees; ++nBaseIndex)
        {
            // get the first instance on this base tree
            CSpeedTreeInstance* pTree = pCullEngine->First3dTree(nBaseIndex);

            // for first tree of base, query global wind strength (unique per base tree due to gusting)
            float fGlobalWindStrength = 0.0f;
            if (pTree)
            {
                float fDontCare = 0.0f;
                pTree->InstanceOf( )->GetGeneralWind( )->GetWindStrengthAndDirection(fGlobalWindStrength, fDontCare, fDontCare, fDontCare);
            }

            // process the local effect for all visible 3D trees
            while (pTree)
            {
                ComputeInstance(pTree, fGlobalWindStrength);
                pTree = pCullEngine->Next3dTree( );
            }
        }
    }

    // free those SpeedWind objects that didn't get an updated time value
    for (st_map_localwind::iterator iMap = m_mWindMap.begin( ); iMap != m_mWindMap.end( ); )
    {
        if (iMap->first->m_cBlendedWind.GetTime( ) != fTime)
        {
            // clear the speedwind pointer from the instance
            iMap->second->SetLocalWind(NULL);
            iMap->first->m_cBlendedWind.Reset( );
            m_lSpareWindEffects.push_front(iMap->first);

            m_mWindMap.erase(iMap++);
        }
        else
            ++iMap;
    }

    // report the time spent computing local wind effects
    cTimer.Stop( );
    return float(cTimer.GetMilliSec( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::NewWindEffect

SWindEffect* CLocalWindEngine::NewWindEffect(void) const
{
    // allocate the new effect
    SWindEffect* pEffect = new ("CLocalWindEngine::SWindEffect") SWindEffect;

    // allocate shader vectors which make shader constant uploads faster (assumes that all local wind SpeedWind objects
    // have the same number of wind and leaf angle matrices [set in CSpeedTreeWrapper::InitSpeedWind])
    pEffect->m_vWindMatrices.resize(c_nNumWindMatricesPerSource);
    pEffect->m_vWindRustleAngles.resize(c_nNumLeafAnglesPerSource);
    pEffect->m_vWindRockAngles.resize(c_nNumLeafAnglesPerSource);

    return pEffect;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::AdvanceWindSources

void CLocalWindEngine::AdvanceWindSources(void)
{
    // advance each source in the engine
    int nNumSources = int(m_vSources.size( ));
    for (int i = 0; i < nNumSources; ++i)
    {
        CLocalWindSource* pSource = m_vSources[i];

        // load the speedwind configuration if not yet done
        if (!pSource->m_bConfigFileLoaded &&
            !pSource->m_bConfigLoadFailed &&
            !pSource->m_strConfigFilename.empty( ))
        {
            // LoadLocalConfig() will use caching, avoiding redundant SpeedWind ini file loads
            (void) LoadLocalConfig(pSource);
        }

        // if the source has just been activated (true for one frame only), start to blend it in
        pSource->m_bJustActivated = pSource->m_bActive && !pSource->m_bLastActiveValue;
        if (pSource->m_bJustActivated)
        {
            pSource->m_fEventTimeMark = m_fTime;
            pSource->m_fBlendValue = 1.0f;
            pSource->m_fBlendDir = -1.0f;
        }

        // if the source has just been deactivated (true for one frame only), start to blend it out
        pSource->m_bJustDeactivated = !pSource->m_bActive && pSource->m_bLastActiveValue;
        if (pSource->m_bJustDeactivated)
        {
            pSource->m_fEventTimeMark = m_fTime;
            pSource->m_fBlendValue = 0.0f;
            pSource->m_fBlendDir = 1.0f;
        }

        // advance the blend if it's active
        if (pSource->m_fBlendValue > -1.0f)
        {
            // is the source deactivating (blending out)?
            if (pSource->m_fBlendDir > 0.0f)
            {
                pSource->m_fBlendValue = (m_fTime - pSource->m_fEventTimeMark) / pSource->m_fFadeOutTime;
            }
            // is the source activating (blending in)?
            else
            {
                pSource->m_fBlendValue = 1.0f - (m_fTime - pSource->m_fEventTimeMark) / pSource->m_fFadeInTime;
            }

            // turn it off when it reaches the fully blended-in or -out point
            if (pSource->m_fBlendValue > 1.0f || pSource->m_fBlendValue < 0.0f)
                pSource->m_fBlendValue = c_fWindBlendOff;
        }

        // retain current value for comparison on next pass
        pSource->m_bLastActiveValue = pSource->m_bActive;
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::AnySourcesAreActive

bool CLocalWindEngine::AnySourcesAreActive(void) const
{
    bool bActive = false;

    int nNumSources = int(m_vSources.size( ));
    for (int nSource = 0; nSource < nNumSources; ++nSource)
    {
        if (m_vSources[nSource]->m_bActive || m_vSources[nSource]->m_fBlendValue != c_fWindBlendOff)
        {
            bActive = true;
            break;
        }
    }

    return bActive;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindEngine::LoadLocalConfig

bool CLocalWindEngine::LoadLocalConfig(CLocalWindSource* pSource) const
{
    bool bSuccess = false;

    // search for previously cache SpeedWind object
    st_map_wind_cache::const_iterator iMap = m_mSpeedWindCache.find(pSource->m_strConfigFilename);
    if (iMap == m_mSpeedWindCache.end( ))
    {
        CSpeedWind cSpeedWind;

        // if no entry found, alloc & load one and add it to the cache
        if (cSpeedWind.Load(pSource->m_strConfigFilename.c_str( )))
        {
            // set quantities to those that we're using in the refapp
            cSpeedWind.SetQuantities(c_nNumWindMatricesPerSource, c_nNumLeafAnglesPerSource);

            // copy this speedwind object to the speedwind cache
            CSpeedWind* pNewEntry = new ("CLocalWindEngine::CSpeedWind") CSpeedWind;
            *pNewEntry = cSpeedWind;
            m_mSpeedWindCache[pSource->m_strConfigFilename] = pNewEntry;
            pSource->m_pWindCacheEntry = pNewEntry;

            pNewEntry->SetGusting(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            pSource->m_bConfigLoadFailed = false;
            pSource->m_bConfigFileLoaded = true;
            bSuccess = true;
        }
        else
        {
            IdvWarning("Failed to load local wind config [%s]\n", pSource->m_strConfigFilename.c_str( ));
            pSource->m_bConfigLoadFailed = true;
            pSource->m_bConfigFileLoaded = false;
        }
    }
    else
    {
        // if already in the cache, use a copy of it
        pSource->m_pWindCacheEntry = iMap->second;
        pSource->m_bConfigLoadFailed = false;
        pSource->m_bConfigFileLoaded = true;
    }

    return bSuccess;
}


#endif // SPEEDTREE_LOCAL_WIND_EFFECTS


