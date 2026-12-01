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


//  NOTE:   The local wind classes presented here are for demonstration purposes
//          only.  As such, their icon sizes and wind strengths are hard coded
//          to match the size of the trees in the SpeedTree tree library.


///////////////////////////////////////////////////////////////////////  
//  Preprocessor

#pragma once
#include "BuildConfig.h"

#ifdef SPEEDTREE_LOCAL_WIND_DEMO

#include "IdvVectorMath.h"
#include "LocalWindEngine.h"


///////////////////////////////////////////////////////////////////////  
//  Forward references

class CLocalWindShotBase;
class CLocalWindFootStep;

///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CLocalWindShotBase*>

DefineAllocator(st_allocator_shotbase);
typedef std::vector<CLocalWindShotBase*, st_allocator_shotbase<CLocalWindShotBase*> > st_vector_windshots;


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager
//
//  Manages 'N' local wind shots fired by the user.
//
//  ** Note this is merely an example class and not intended as part of the
//     general local wind solution (it's #ifdef'd with SPEEDTREE_LOCAL_WIND_DEMO)

class CLocalWindShotManager
{
public:
        enum EShotType
        {
            STRAIGHT, GRENADE, FOOTSTEPS, NUM_SHOT_TYPES
        };

                                CLocalWindShotManager( );
                                ~CLocalWindShotManager( );

        void                    Shoot(EShotType eType, float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);
        void                    ShootNext(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);

        void                    Advance(float fTime);
        void                    GetSpeedTreeWindSources(st_vector_windsource& vSources);

        void                    CycleNextShotUp(void);
        void                    CycleNextShotDown(void);

        EShotType               NextShotType(void) const    { return m_eNextShot; }
        unsigned int            NumActiveShots(void) const  { return (unsigned int) m_vShots.size( ); }

        void                    GetSpeedWindProfiles(st_vector_string& vSourceFilenames);

protected:
        void                    ShootStraight(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);
        void                    LobExplosive(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);
        void                    FootSteps(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);
        void                    DeleteShot(CLocalWindShotBase* pShot) const;

        st_vector_windshots     m_vShots;
        float                   m_fTime;
        float                   m_fHeightOfTallestTree;
        EShotType               m_eNextShot;
        CLocalWindFootStep*     m_pFootStepOnNextFrame;
        bool                    m_bSkippedOneStep;
};


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotBase
//
//  Base class for all types of wind shots
//
//  ** Note this is merely an example class and not intended as part of the
//     general local wind solution (it's #ifdef'd with SPEEDTREE_LOCAL_WIND_DEMO)

class CLocalWindShotBase
{
public:
                                            CLocalWindShotBase(void) :
                                                m_eShotType(CLocalWindShotManager::STRAIGHT),
                                                m_fStartTime(0.0f),
                                                m_fEndTime(0.0f),
                                                m_bInDecay(false)
                                            {
                                            }
virtual                                     ~CLocalWindShotBase( ) { }

virtual bool                                Advance(float fTime, float fElapsedTime) = 0;
virtual void                                FillLocalWindStruct(CLocalWindSource& sSource) = 0;

virtual void                                SetStartTime(float fTime)           { m_fStartTime = fTime; }
virtual void                                SetEndTime(float fTime)             { m_fEndTime = fTime; }
virtual CLocalWindShotManager::EShotType    ShotType(void) const                { return m_eShotType; }
        CLocalWindSource*                   Source(void)                        { return &m_cSource; }
        const st_string&                    GetSourceFilename(void) const       { return m_strSpeedWindFilename; }

protected:
        CLocalWindShotManager::EShotType    m_eShotType;
        float                               m_fStartTime;
        float                               m_fEndTime;
        bool                                m_bInDecay;
        st_string                           m_strSpeedWindFilename;

        CLocalWindSource                    m_cSource;
};


///////////////////////////////////////////////////////////////////////  
//  CLocalWindStraightShot
//
//  Wind shot that goes straight then peters out.
//
//  ** Note this is merely an example class and not intended as part of the
//     general local wind solution (it's #ifdef'd with SPEEDTREE_LOCAL_WIND_DEMO)

class CLocalWindStraightShot : public CLocalWindShotBase
{
public:
                        CLocalWindStraightShot(float fSpeed, float fMaxStrength, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition);      
virtual                 ~CLocalWindStraightShot( ) { }

virtual bool            Advance(float fTime, float fElapsedTime);
virtual void            FillLocalWindStruct(CLocalWindSource& sSource);

protected:
        idv::Vec3       m_vecPosition;
        idv::Vec3       m_vecDirection;
        float           m_fSpeed;
        float           m_fMaxStrength;
        float           m_fStrength;
        float           m_fSize;

static  const float     c_fFadeInTime;
static  const float     c_fFadeOutTime;
};


///////////////////////////////////////////////////////////////////////  
//  CLocalWindLobbedExplosive
//
//  An object is lobbed out and explodes when it hits the ground.
//
//  ** Note this is merely an example class and not intended as part of the
//     general local wind solution (it's #ifdef'd with SPEEDTREE_LOCAL_WIND_DEMO)

class CLocalWindLobbedExplosive : public CLocalWindShotBase
{
public:
                        CLocalWindLobbedExplosive(float fSpeed, float fMaxStrength, idv::Vec3 vecDirection, idv::Vec3 vecPosition);     
virtual                 ~CLocalWindLobbedExplosive( ) { }

virtual bool            Advance(float fTime, float fElapsedTime);
virtual void            FillLocalWindStruct(CLocalWindSource& sSource);

protected:
        idv::Vec3       m_vecPosition;
        idv::Vec3       m_vecOriginalPosition;
        idv::Vec3       m_vecDirection;
        float           m_fSpeed;
        float           m_fMaxStrength;
        float           m_fStrength;
        float           m_fInitialVerticalVelocity;
        float           m_fStrikeTime;
        float           m_fExplosionPercent;

static  const float     c_fFadeInTime;
static  const float     c_fFadeOutTime;
static  const float     c_fExplosionStrength;
};


///////////////////////////////////////////////////////////////////////  
//  CLocalWindFootStep
//
//  Single footstep pattern that impulses when it hits the ground.
//
//  ** Note this is merely an example class and not intended as part of the
//     general local wind solution (it's #ifdef'd with SPEEDTREE_LOCAL_WIND_DEMO)

class CLocalWindFootStep : public CLocalWindShotBase
{
public:
                        CLocalWindFootStep(float fSpeed, idv::Vec3 vecDirection, idv::Vec3 vecPosition);        
virtual                 ~CLocalWindFootStep( ) { }

virtual bool            Advance(float fTime, float fElapsedTime);
virtual void            FillLocalWindStruct(CLocalWindSource& sSource);

        void            SetSinOffset(float fOffset)             { m_fSinOffset = fOffset; }
        void            SetImpactStrength(float fStrength)      { m_fImpactStrength = fStrength; }
        void            SetHalfWaveLength(float fWaveLength)    { m_fHalfWaveLength = fWaveLength; }
        void            SetStepHeight(float fHeight)            { m_fStepHeight = fHeight; }

protected:
        idv::Vec3       m_vecPosition;
        idv::Vec3       m_vecDirection;
        float           m_fSpeed;
        float           m_fStrength;
        float           m_fSinOffset;
        float           m_fImpactStrength;
        float           m_fHalfWaveLength;
        float           m_fStepHeight;
        float           m_fImpactTime;
        float           m_fSize;

static  const float     c_fFadeInTime;
static  const float     c_fFadeOutTime;
};

#endif // SPEEDTREE_LOCAL_WIND_DEMO
