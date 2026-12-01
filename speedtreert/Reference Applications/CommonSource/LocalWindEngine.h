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

#pragma once
#include "BuildConfig.h"

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
#include "IdvGlobal.h"
#include "IdvVectorMath.h"
#include "SpeedTreeWrapper.h"


///////////////////////////////////////////////////////////////////////  
//  Forward references

class CSpeedTreeCullEngine;


///////////////////////////////////////////////////////////////////////  
//  Constants

const float c_fMinFadeTime = 0.01f;     // in seconds
const float c_fWindBlendOff = -1.0f;    // flag for CLocalWindSource::m_fBlendValue


///////////////////////////////////////////////////////////////////////  
//  class CLocalWindSource
//
//  Encapsulates a single local wind source which is essentially an omni-directional
//  point source with adjustable strength.

class CLocalWindSource
{
public:
                            CLocalWindSource( ) :
                                // user parameters
                                  m_fStrength(1.0f)
                                , m_fVerticalOffset(0.0f)
                                , m_fFadeInTime(0.5f)
                                , m_fFadeOutTime(2.5f)
                                , m_bActive(true)
                                , m_fInfluenceExponent(0.45f)
                                // internal states
                                , m_bLastActiveValue(false)
                                , m_fBlendValue(-1.0f)
                                , m_fBlendDir(0.0f)
                                , m_fEventTimeMark(0.0f)
                                , m_bJustActivated(true)
                                , m_bJustDeactivated(false)
                                , m_bConfigFileLoaded(false)
                                , m_bConfigLoadFailed(false)
                                , m_pWindCacheEntry(NULL)
                            {
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
                                m_afIconColor[0] = m_afIconColor[1] = m_afIconColor[2] = m_afIconColor[3] = 1.0f;
                                m_fIconSize = 1.0f;
#endif
                            }

        // mutators
        void                SetPosition(const idv::Vec3& vPos)          { m_vPos = vPos; }
        void                SetStrength(float fStrength)                { m_fStrength = fStrength; }
        void                SetVerticalOffset(float fOffset)            { m_fVerticalOffset = fOffset; }
        void                SetFadeTimes(float fIn, float fOut)         { m_fFadeInTime = st_max(c_fMinFadeTime, fIn); m_fFadeOutTime = st_max(c_fMinFadeTime, fOut); }
        void                SetConfigFile(const st_string& strFilename) { m_strConfigFilename = strFilename; }
        void                SetActiveState(bool bActive)                { m_bActive = bActive; }
        void                SetInfluenceExponent(float fExponent)       { m_fInfluenceExponent = fExponent; }

        // inspectors
        const idv::Vec3&    Position(void) const                        { return m_vPos; }
        float               Strength(void) const                        { return m_fStrength; }
        float               VerticalOffset(void) const                  { return m_fVerticalOffset; }
        void                GetFadeTimes(float& fIn, float& fOut) const { fIn = m_fFadeInTime; fOut = m_fFadeOutTime; }
        bool                IsActive(void) const                        { return m_bActive; }
        bool                ConfigIsLoaded(void) const                  { return m_bConfigFileLoaded; }
        float               BlendValue(void) const                      { return m_fBlendValue; }

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
        void                SetIconColor(const float afColor[4])        { memcpy(m_afIconColor, afColor, 4 * sizeof(float)); }
        void                SetIconSize(float fSize)                    { m_fIconSize = fSize; }

        const float*        IconColor(void) const                       { return m_afIconColor; }
        float               IconSize(void) const                        { return m_fIconSize; }
#endif

        friend class CLocalWindEngine;
        friend class CSortBySpeedWindPtr;

private:
        // user parameters
        idv::Vec3           m_vPos;                 
        float               m_fStrength;
        float               m_fVerticalOffset;      // some local sources, like explosions are more effective if the location is 
                                                    // higher than the rendered location; use this to offset it
        float               m_fFadeInTime;          // used to blend in a newly added source to avoid jerking; in seconds
        float               m_fFadeOutTime;         // used to blend out a newly removed source to avoid jerking; in seconds
        st_string           m_strConfigFilename;    // filename of SpeedWind .ini file
        bool                m_bActive;              // is the source currently active (affecting the scene)
        float               m_fInfluenceExponent;   // used to control how quickly influence tapers over distance

        // internal states
        bool                m_bLastActiveValue;     // used to track just-active and just-inactive events
        float               m_fBlendValue;          // used to blend the local source back into the global wind source when it
                                                    // is deactivated; [0.0, 1.0] means active, c_fWindBlendOff (-1.0f) is not 
                                                    // active; 0.0 is not blended at all, 1.0 is fully blended into the global source
        float               m_fBlendDir;            // +1.0 if the source is deactivating, -1.0 if it's activating
        float               m_fEventTimeMark;       // used to mark the current time when a source was activated or deactivated
        bool                m_bJustActivated;       // true for one frame if a source has just become active; false otherwise
        bool                m_bJustDeactivated;     // true for one frame if a source has just become inactive; false otherwise
        bool                m_bConfigFileLoaded;
        bool                m_bConfigLoadFailed;    // flag to record if a new SpeedWind .ini file load has failed

        CSpeedWind*         m_pWindCacheEntry;
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
        float               m_afIconColor[4];
        float               m_fIconSize;
#endif
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CLocalWindSource*>
DefineAllocator(st_allocator_windsource);
typedef std::vector<CLocalWindSource*, st_allocator_windsource<CLocalWindSource*> > st_vector_windsource;

// define vector<const CSpeedWind*>
DefineAllocator(st_allocator_speedwindcp);
typedef std::vector<const CSpeedWind*, st_allocator_windsource<const CSpeedWind*> > st_vector_speedwindcp;


///////////////////////////////////////////////////////////////////////  
//  struct SWindEffect

struct SWindEffect
{
        SWindEffect( ) :
            m_bReturningToGlobal(false)
        {
            m_cBlendedWind.SetQuantities(c_nNumWindMatricesPerSource, c_nNumLeafAnglesPerSource);
            m_cBlendedWind.SetGusting(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            m_cMasterBlend.SetQuantities(c_nNumWindMatricesPerSource, c_nNumLeafAnglesPerSource);
            m_cMasterBlend.SetGusting(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        }
 
        void ExtractShaderConstants(const CSpeedWind* pOverride = NULL)
        {
            const CSpeedWind* pWindObject = pOverride ? pOverride : &m_cBlendedWind;

            // query and copy the matrices into upload-ready vector
            st_assert(int(m_vWindMatrices.size( )) == c_nNumWindMatricesPerSource);
            for (int i = 0; i < c_nNumWindMatricesPerSource; ++i)
                m_vWindMatrices[i] = pWindObject->GetWindMatrix((unsigned int) i);

            // query and copy the rock angles into upload-ready vector
            st_assert(int(m_vWindRockAngles.size( )) == c_nNumLeafAnglesPerSource);
            if (!m_vWindRockAngles.empty( ))
                (void) pWindObject->GetRockAngles(&m_vWindRockAngles[0]);

            // query and copy the rustle angles into upload-ready vector
            st_assert(int(m_vWindRustleAngles.size( )) == c_nNumLeafAnglesPerSource);
            if (!m_vWindRustleAngles.empty( ))
                (void) pWindObject->GetRustleAngles(&m_vWindRustleAngles[0]);
        }

        CSpeedWind              m_cBlendedWind;         // used to blend together the effects of the m_vSources SpeedWind objects
        CSpeedWind              m_cMasterBlend;         // used to blend between the global wind effect and m_cBlendedWind

        st_vector_cfloat_p      m_vWindMatrices;        // vector of float pointers storing wind matrices for each matrix defined by SpeedWind
        st_vector_float         m_vWindRockAngles;      // table of leaf rock angles shared by all base trees
        st_vector_float         m_vWindRustleAngles;    // table of leaf rustle angles shared by all base trees

        bool                    m_bReturningToGlobal;   
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<SWindEffect*>
DefineAllocator(st_allocator_windeffect);
typedef std::list<SWindEffect*, st_allocator_windeffect<SWindEffect*> > st_list_windeffect;

// define map<SWindEffect*, CSpeedTreeInstance*>
class CSpeedTreeInstance;
DefineAllocator(st_allocator_windmap);
typedef std::map<SWindEffect*, CSpeedTreeInstance*, std::less<SWindEffect*>, st_allocator_windmap<std::pair<SWindEffect*, CSpeedTreeInstance*> > > st_map_localwind;

// define map<st_string, CSpeedWind*>
DefineAllocator(st_allocator_wind_cache);
typedef std::map<st_string, CSpeedWind*, std::less<st_string>, st_allocator_wind_cache<std::pair<st_string, CSpeedWind*> > > st_map_wind_cache;


///////////////////////////////////////////////////////////////////////  
//  class CLocalWindEngine

class CLocalWindEngine
{
public:
                                    CLocalWindEngine( );
virtual                             ~CLocalWindEngine( );

        void                        SetSources(const st_vector_windsource& vSources);
        void                        GetSources(st_vector_windsource& vSources) const    { vSources = m_vSourcesUnsorted; }
        float                       Compute(CSpeedTreeCullEngine* pCullEngine, int nNumBaseTrees, float fTime, bool bAdvanceSources);
        bool                        AnySourcesAreActive(void) const;
        bool                        LoadLocalConfig(CLocalWindSource* pSource) const;

private:
        void                        ComputeInstance(CSpeedTreeInstance* pTree, float fGlobalWindStrength);
        SWindEffect*                GetInstanceLocalWindObject(CSpeedTreeInstance* pTree);
        SWindEffect*                NewWindEffect(void) const;
        void                        AdvanceWindSources(void);

        float                       m_fTime;                // time synced to the forest class (set through Compute())
        st_vector_windsource        m_vSources;             // all of the local wind sources in the scene
        st_vector_windsource        m_vSourcesUnsorted;
        st_map_localwind            m_mWindMap;             // maps set of SWindEffect objects to tree instance that they govern
        st_list_windeffect          m_lSpareWindEffects;    // used to store inactive SWindEffect structures for later reuse

mutable st_map_wind_cache           m_mSpeedWindCache;
};

#endif // SPEEDTREE_LOCAL_WIND_EFFECTS
