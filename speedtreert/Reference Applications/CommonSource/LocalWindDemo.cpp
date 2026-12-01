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

#include "LocalWindDemo.h"


//  NOTE:   The local wind classes presented here are for demonstration purposes
//          only.  As such, their icon sizes and wind strengths are hard coded
//          to match the size of the trees in the SpeedTree tree library.

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
#include "UpVector.h"


///////////////////////////////////////////////////////////////////////  
//  Constants

const char* c_apszShotTypes[CLocalWindShotManager::NUM_SHOT_TYPES] = { "Straight", "Explosive", "Footsteps" };
const float CLocalWindStraightShot::c_fFadeInTime = 3.0f;
const float CLocalWindStraightShot::c_fFadeOutTime = 5.0f;
const float CLocalWindLobbedExplosive::c_fFadeInTime = 0.0f;
const float CLocalWindLobbedExplosive::c_fFadeOutTime = 3.0f;
const float CLocalWindLobbedExplosive::c_fExplosionStrength = 200.0f;
const float CLocalWindFootStep::c_fFadeInTime = 0.25f;
const float CLocalWindFootStep::c_fFadeOutTime = 0.5f;


///////////////////////////////////////////////////////////////////////  
//  CLocalWindStraightShot::CLocalWindStraightShot

CLocalWindStraightShot::CLocalWindStraightShot(float fSpeed, float fMaxStrength, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition) :
    m_vecPosition(vecPosition),
    m_vecDirection(vecDirection),
    m_fSpeed(fSpeed),
    m_fMaxStrength(fMaxStrength),
    m_fStrength(0.0f),
    m_fSize(10.0f)
{
    const st_string c_strStraightShotFile = "SteadyLocalWind.ini";

    m_strSpeedWindFilename = CSpeedTreeResource::FindFile(c_strStraightShotFile);
    if (m_strSpeedWindFilename.empty( ))
        IdvWarning("Local wind demo system cannot find [%s]", c_strStraightShotFile.c_str( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindStraightShot::Advance

bool CLocalWindStraightShot::Advance(float fTime, float fElapsedTime)
{
    // expected to return true if the source has ended
    bool bDie = false;

    // advance the source and keep it from going below the ground
    m_vecPosition += m_vecDirection * (m_fSpeed * fElapsedTime);
    if (m_vecPosition[2] < m_fSize * 0.5f)
        m_vecPosition[2] = m_fSize * 0.5f;

    // the strength of the source is constant; CLocalWindEngine will automatically
    // ramp it up and down at start and finish
    m_fStrength = m_fMaxStrength;

    // if the source has entered the time to begin fading, flag it
    if (fTime > m_fEndTime - c_fFadeOutTime)
    {
        // flag the local wind engine to begin fading the source out
        m_bInDecay = true; 

        // kill the source if it's run its course
        if (fTime > m_fEndTime)
            bDie = true;
    }
    else
    {
        // keep the local wind engine from fading the source out
        m_bInDecay = false; 
    }

    m_fSpeed *= 1.0f - (fElapsedTime * 2.0f);

    return bDie;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindStraightShot::FillLocalWindStruct

void CLocalWindStraightShot::FillLocalWindStruct(CLocalWindSource& cSource)
{
    cSource.SetConfigFile(m_strSpeedWindFilename);

    cSource.SetPosition(Convert3d(m_vecPosition));
    cSource.SetStrength(m_fStrength);
    cSource.SetIconSize(m_fSize);
    cSource.SetActiveState(!m_bInDecay);
    cSource.SetFadeTimes(c_fFadeInTime, c_fFadeOutTime);
    cSource.SetVerticalOffset(0.0f);

    float afColor[4] = { 0.5f, 1.0f, 1.0f, 1.0f };
    cSource.SetIconColor(afColor);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindLobbedExplosive::CLocalWindLobbedExplosive

CLocalWindLobbedExplosive::CLocalWindLobbedExplosive(float fSpeed, float fMaxStrength, idv::Vec3 vecDirection, idv::Vec3 vecPosition) :
    m_vecPosition(vecPosition[0], vecPosition[1], vecPosition[2] - 20.0f),
    m_vecOriginalPosition(vecPosition[0], vecPosition[1], vecPosition[2] - 20.0f),
    m_vecDirection(vecDirection[0], vecDirection[1], 0.0f),
    m_fSpeed(fSpeed),
    m_fMaxStrength(fMaxStrength),
    m_fStrength(0.0f),
    m_fInitialVerticalVelocity((vecDirection[2] + 1.0f) * fSpeed),
    m_fStrikeTime(-1.0f),
    m_fExplosionPercent(0.0f)
{
    m_vecDirection.Normalize( );
    
    const st_string c_strExplosiveFile = "ExplosionLocalWind.ini";

    m_strSpeedWindFilename = CSpeedTreeResource::FindFile(c_strExplosiveFile);
    if (m_strSpeedWindFilename.empty( ))
        IdvWarning("Local wind demo system cannot find [%s]", c_strExplosiveFile.c_str( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindLobbedExplosive::Advance

bool CLocalWindLobbedExplosive::Advance(float fTime, float fElapsedTime)
{
    bool bDie = false;

    // constants
    const float c_fStrikeLength = 5.0f;
    const float c_fExplosionLength = 4.0f;

    // visualize the 'grenade' on its path
    if (m_fStrikeTime < 0.0f)
    {
        m_vecPosition += m_vecDirection * (m_fSpeed * fElapsedTime);

        const float c_fGravity = 300.0f;
        float fTimeSinceLaunch = fTime - m_fStartTime;
        float fDeltaZ = (m_fInitialVerticalVelocity * fTimeSinceLaunch) - (0.5f * c_fGravity * fTimeSinceLaunch * fTimeSinceLaunch);
        m_vecPosition[2] = m_vecOriginalPosition[2] + fDeltaZ;

        if (m_vecPosition[2] < 0.0f && fDeltaZ < 0.0f)
            m_fStrikeTime = fTime;
    }

    // visual the explosion (the 'grenade' has hit the ground)
    m_fStrength = 0.0f;
    m_fExplosionPercent = 0.0f;
    if (m_fStrikeTime > 0.0f)
    {
        float fTimeSinceStrike = fTime - m_fStrikeTime;

        m_fStrength = c_fExplosionStrength;

        if (fTimeSinceStrike > c_fExplosionLength * 0.01f)
            m_bInDecay = true;
        if (fTimeSinceStrike > c_fExplosionLength * 0.01f + c_fFadeOutTime)
            bDie = true;

        m_fExplosionPercent = fTimeSinceStrike / c_fStrikeLength;
        if (m_fExplosionPercent > 1.0f)
            m_fExplosionPercent = 1.0f;

        m_fStrength = c_fExplosionStrength;

        float fPercent = (fTime - (m_fStrikeTime + c_fFadeInTime)) / (c_fExplosionLength - c_fFadeInTime);
        fPercent = 1.0f - fPercent;
        m_fStrength = c_fExplosionStrength * powf(fPercent, 15.0f); 
    }

    return bDie;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindLobbedExplosive::FillLocalWindStruct

void CLocalWindLobbedExplosive::FillLocalWindStruct(CLocalWindSource& cSource)
{
    cSource.SetConfigFile(m_strSpeedWindFilename);
    cSource.SetPosition(Convert3d(m_vecPosition));
    cSource.SetStrength(m_fStrength);
    cSource.SetActiveState(!m_bInDecay);
    cSource.SetFadeTimes(c_fFadeInTime, c_fFadeOutTime);

    if (m_fStrikeTime < 0.0f)
    {
        // before the strike, it's critical that the source be inactive
        cSource.SetStrength(0.0f);
        cSource.SetActiveState(false);

        cSource.SetIconSize(5.0f);
        cSource.SetVerticalOffset(0.0f);

        float afColor[4] = { 1.0f, 0.1f, 0.1f, 1.0f };
        cSource.SetIconColor(afColor);
    }
    else
    {
        cSource.SetStrength(80.0f);

        float fPercent = st_min(m_fExplosionPercent * 15.0f, 1.0f);
        cSource.SetIconSize((c_fExplosionStrength * 0.15f) + (c_fExplosionStrength * powf(fPercent, 0.3f) * 1.5f));
        cSource.SetVerticalOffset(20.0f);

        float afColor[4] = { 1.0f, 0.5f, 0.1f, 1.0f - powf(fPercent, 1.0f) };
        cSource.SetIconColor(afColor);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindFootStep::CLocalWindFootStep

CLocalWindFootStep::CLocalWindFootStep(float fSpeed, idv::Vec3 vecDirection, idv::Vec3 vecPosition) :
    m_vecPosition(vecPosition[0], vecPosition[1], 0.0f),
    m_vecDirection(vecDirection[0], vecDirection[1], 0.0f),
    m_fSpeed(fSpeed),
    m_fStrength(0.0f),
    m_fSinOffset(0.0f),
    m_fImpactStrength(0.0f),
    m_fHalfWaveLength(1.0f),
    m_fStepHeight(1.0f),
    m_fImpactTime(-1.0f),   
    m_fSize(12.0f)
{
    const st_string c_strFootStepFile = "FootstepLocalWind.ini";

    m_strSpeedWindFilename = CSpeedTreeResource::FindFile(c_strFootStepFile);
    if (m_strSpeedWindFilename.empty( ))
        IdvWarning("Local wind demo system cannot find [%s]", c_strFootStepFile.c_str( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindFootStep::Advance

bool CLocalWindFootStep::Advance(float fTime, float fElapsedTime)
{
    bool bDie = false;

    float fFrequency = 1.0f / (2.0f * m_fHalfWaveLength);
    float fHeight = sinf(((fTime - m_fStartTime) * fFrequency) + m_fSinOffset);

    m_fStrength = 0.0f;
    if (fHeight > 0.0f)
    {
        m_fImpactTime = -1.0f;
        m_vecPosition += m_vecDirection * fElapsedTime * m_fSpeed;
        m_vecPosition[2] = fHeight * m_fStepHeight;
    }
    else
    {
        m_vecPosition[2] = 0.0f;

        if (m_fImpactTime < 0.0f)
            m_fImpactTime = fTime;

        float fImpulseTime = fTime - m_fImpactTime;
        if (fImpulseTime > 0.0f)
        {
            float fHalfTime = m_fHalfWaveLength * idv::Pi;

            float fQuarterTime = fHalfTime * 0.5f;
            float fPercent = 0.0f;
            if (fImpulseTime <= fQuarterTime)
            {
                fPercent = (fQuarterTime - fImpulseTime) / fQuarterTime;
            }
            else
            {
                fPercent = (fImpulseTime - fQuarterTime) / (fHalfTime + fQuarterTime);
            }
            
            fPercent = 1.0f - fPercent;
            m_fStrength = m_fImpactStrength * powf(fPercent, 2.0f);
        }
    }

    m_vecPosition[2] += m_fSize * 0.5f; // keep the thing from cutting through the ground

    float fFinalTime = m_fEndTime + c_fFadeOutTime;

    if (fTime > m_fEndTime)
        m_bInDecay = true;

    if (fTime > fFinalTime)
        bDie = true;

    return bDie;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindFootStep::FillLocalWindStruct

void CLocalWindFootStep::FillLocalWindStruct(CLocalWindSource& cSource)
{
    cSource.SetConfigFile(m_strSpeedWindFilename);
    cSource.SetPosition(Convert3d(m_vecPosition));
    cSource.SetStrength(m_fStrength);
    cSource.SetActiveState(!m_bInDecay);
    cSource.SetFadeTimes(c_fFadeInTime, c_fFadeOutTime);
    cSource.SetIconSize(m_fSize);
    cSource.SetVerticalOffset(30.0f);
    cSource.SetInfluenceExponent(0.65f);

    float afColor[4] = { 0.5f, 1.0f, 0.5f, 1.0f };
    cSource.SetIconColor(afColor);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::CLocalWindShotManager

CLocalWindShotManager::CLocalWindShotManager( ) :
    m_fTime(0.0f),
    m_fHeightOfTallestTree(0.0f),
    m_eNextShot(GRENADE),
    m_pFootStepOnNextFrame(NULL),
    m_bSkippedOneStep(false)
{
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::~CLocalWindShotManager

CLocalWindShotManager::~CLocalWindShotManager( )
{
    for (int i = 0; i < int(m_vShots.size( )); ++i)
        DeleteShot(m_vShots[i]);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::Advance

void CLocalWindShotManager::Advance(float fTime)
{
    float fElapsedTime = fTime - m_fTime;
    m_fTime = fTime;

    for (int i = 0; i < (int) m_vShots.size( ); ++i)
    {
        if (m_vShots[i]->Advance(fTime, fElapsedTime))
        {
            DeleteShot(m_vShots[i]);
            m_vShots.erase(m_vShots.begin( ) + i--);
        }
    }

    if (m_pFootStepOnNextFrame)
    {
        if (m_bSkippedOneStep)
        {
            m_vShots.push_back(m_pFootStepOnNextFrame);
            m_pFootStepOnNextFrame = NULL;
        }
        else
        {
            m_bSkippedOneStep = true;
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::GetSpeedTreeWindSources

void CLocalWindShotManager::GetSpeedTreeWindSources(st_vector_windsource& vSources)
{
    // make sure the vector contains only what we put in it
    vSources.clear( );

    for (int i = 0; i < int(m_vShots.size( )); ++i)
    {
        CLocalWindSource* pSource = m_vShots[i]->Source( );
        m_vShots[i]->FillLocalWindStruct(*pSource);
        vSources.push_back(pSource);
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::ShootNext

void CLocalWindShotManager::ShootNext(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition)
{
    Shoot(m_eNextShot, fChargeTime, vecDirection, vecPosition);
}


///////////////////////////////////////////////////////////////////////  
//  ConvertDir

inline idv::Vec3 ConvertDir(const idv::Vec3& vSource)
{
#ifdef SPEEDTREE_UPVECTOR_Y
    #ifdef SPEEDTREE_LEFT_HANDED_COORDS
        return idv::Vec3(vSource[0], -vSource[2], vSource[1]);
    #else
        return idv::Vec3(-vSource[0], vSource[2], vSource[1]);
    #endif
#else
    #ifdef SPEEDTREE_LEFT_HANDED_COORDS
        return idv::Vec3(-vSource[0], -vSource[1], vSource[2]);
    #else
        return vSource;
    #endif
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::Shoot

void CLocalWindShotManager::Shoot(EShotType eType, float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition)
{
    idv::Vec3 vecAdjustedDirection = ConvertDir(vecDirection);
    idv::Vec3 vecAdjustedPosition = Convert3d(vecPosition);

    switch (eType)
    {
    case STRAIGHT:
        ShootStraight(fChargeTime, vecAdjustedDirection, vecAdjustedPosition);
        break;
    case GRENADE:
        LobExplosive(fChargeTime, vecAdjustedDirection, vecAdjustedPosition);
        break;
    case FOOTSTEPS:
        FootSteps(fChargeTime, vecAdjustedDirection, vecAdjustedPosition);
        break;
    default:
        IdvWarning("CLocalWindShotManager::Shoot() - Unsupported wind type [%d].\n", static_cast<int>(m_eNextShot));
    }
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::ShootStraight

void CLocalWindShotManager::ShootStraight(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition)
{
    CLocalWindStraightShot* pShot = new ("CLocalWindShotManager::CLocalWindStraightShot") CLocalWindStraightShot(fChargeTime * 500.0f, 50.0f, vecDirection, vecPosition);
    pShot->SetStartTime(m_fTime);
    pShot->SetEndTime(m_fTime + 12.0f);
    m_vShots.push_back(pShot);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::LobExplosive

void CLocalWindShotManager::LobExplosive(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition)
{
    CLocalWindLobbedExplosive* pShot = new ("CLocalWindShotManager::CLocalWindLobbedExplosive") CLocalWindLobbedExplosive((fChargeTime * 100.0f) + 150.0f, 50.0f, vecDirection, vecPosition);
    pShot->SetStartTime(m_fTime);
    pShot->SetEndTime(m_fTime + 12.0f);
    m_vShots.push_back(pShot);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::FootSteps

void CLocalWindShotManager::FootSteps(float fChargeTime, const idv::Vec3& vecDirection, const idv::Vec3& vecPosition)
{
    // footsteps
    const float c_fStepTime = 12.0f;
    const float c_fStepImpact = 50.0f;
    const float c_fStepHalfWaveLength = 0.125f;
    const float c_fStepHeight = 70.0f;

    idv::Vec3 vecFlatDirection = vecDirection;
    vecFlatDirection[2] = 0.0f;
    vecFlatDirection.Normalize( );

    idv::RotTransform matRotate;
    matRotate.RotateZ(90.0f);
    idv::Vec3 vecPerpendicular = vecFlatDirection * matRotate;

    const float c_fSeparation = 12.0f;
    float fSpeed = (fChargeTime * 100.0f) + 100.0f;
    idv::Vec3 vecRightFoot = vecPosition + (vecPerpendicular * -c_fSeparation);
    idv::Vec3 vecLeftFoot = vecPosition + (vecPerpendicular * c_fSeparation);
    vecLeftFoot = vecLeftFoot - (vecFlatDirection * (fSpeed * c_fStepHalfWaveLength * idv::Pi));

    CLocalWindFootStep* pShot = new ("CLocalWindShotManager::CLocalWindFootStep") CLocalWindFootStep(fSpeed, vecFlatDirection, vecLeftFoot);
    pShot->SetStartTime(m_fTime);
    pShot->SetEndTime(m_fTime + c_fStepTime);
    pShot->SetImpactStrength(c_fStepImpact);
    pShot->SetHalfWaveLength(c_fStepHalfWaveLength);
    pShot->SetSinOffset(0.0f);
    pShot->SetStepHeight(c_fStepHeight);
    m_vShots.push_back(pShot);

    m_pFootStepOnNextFrame = new ("CLocalWindShotManager::CLocalWindFootStep") CLocalWindFootStep(fSpeed, vecFlatDirection, vecRightFoot);
    m_pFootStepOnNextFrame->SetStartTime(m_fTime);
    m_pFootStepOnNextFrame->SetEndTime(m_fTime + c_fStepTime);
    m_pFootStepOnNextFrame->SetImpactStrength(c_fStepImpact);
    m_pFootStepOnNextFrame->SetHalfWaveLength(c_fStepHalfWaveLength);
    m_pFootStepOnNextFrame->SetSinOffset(idv::Pi);
    m_pFootStepOnNextFrame->SetStepHeight(c_fStepHeight);
    m_bSkippedOneStep = false;
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::CycleNextShotUp

void CLocalWindShotManager::CycleNextShotUp(void)
{
    int nCurrentShot = static_cast<int>(m_eNextShot);
    ++nCurrentShot;

    if (nCurrentShot == static_cast<int>(NUM_SHOT_TYPES))
        nCurrentShot = 0;

    m_eNextShot = static_cast<EShotType>(nCurrentShot);

    IdvReport("\"%s\" armed.\n", c_apszShotTypes[nCurrentShot]);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::CycleNextShotDown

void CLocalWindShotManager::CycleNextShotDown(void)
{
    int nCurrentShot = static_cast<int>(m_eNextShot);
    --nCurrentShot;

    if (nCurrentShot < 0)
        nCurrentShot = static_cast<int>(NUM_SHOT_TYPES) - 1;

    m_eNextShot = static_cast<EShotType>(nCurrentShot);
    IdvReport("\"%s\" armed.\n", c_apszShotTypes[nCurrentShot]);
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::GetSpeedWindProfiles

void CLocalWindShotManager::GetSpeedWindProfiles(st_vector_string& vSourceFilenames)
{
    vSourceFilenames.clear( );

    // prime the SpeedWind cache by creating one source of each type (this is pretty hacky)
    CLocalWindStraightShot cStraight(0.0f, 1.0f, idv::Vec3(1.0f, 0.0f, 0.0f), idv::Vec3(0.0f, 0.0f, 0.0f));
    vSourceFilenames.push_back(cStraight.GetSourceFilename( ));

    CLocalWindLobbedExplosive cExplosive(0.0f, 1.0f, idv::Vec3(1.0f, 0.0f, 0.0f), idv::Vec3(0.0f, 0.0f, 0.0f));
    vSourceFilenames.push_back(cExplosive.GetSourceFilename( ));

    CLocalWindFootStep cFootSteps(1.0f, idv::Vec3(1.0f, 0.0f, 0.0f), idv::Vec3(0.0f, 0.0f, 0.0f));
    vSourceFilenames.push_back(cFootSteps.GetSourceFilename( ));
}


///////////////////////////////////////////////////////////////////////  
//  CLocalWindShotManager::DeleteShot

void CLocalWindShotManager::DeleteShot(CLocalWindShotBase* pShot) const
{
    if (pShot)
    {
        if (pShot->ShotType( ) == STRAIGHT)
        {
            CLocalWindStraightShot* pDerivedShot = (CLocalWindStraightShot*) pShot;
            st_delete<CLocalWindStraightShot>(pDerivedShot, "CLocalWindShotManager::CLocalWindStraightShot");
        }
        else if (pShot->ShotType( ) == GRENADE)
        {
            CLocalWindLobbedExplosive* pDerivedShot = (CLocalWindLobbedExplosive*) pShot;
            st_delete<CLocalWindLobbedExplosive>(pDerivedShot, "CLocalWindShotManager::CLocalWindLobbedExplosive");
        }
        else if (pShot->ShotType( ) == FOOTSTEPS)
        {
            CLocalWindFootStep* pDerivedShot = (CLocalWindFootStep*) pShot;
            st_delete<CLocalWindFootStep>(pDerivedShot, "CLocalWindShotManager::CLocalWindFootStep");
        }
    }
}

#endif
