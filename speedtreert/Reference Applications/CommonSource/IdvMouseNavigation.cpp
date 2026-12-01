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

#include "IdvMouseNavigation.h"
#include "UpVector.h"
#include <math.h>
#include <stdio.h>


///////////////////////////////////////////////////////////////////////  
//  Constants

const float c_fSpeedUpScale = 3.0f;
const float c_fSlowDownScale = 0.15f;


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::CMouseNavigation

CMouseNavigation::CMouseNavigation( ) :
#ifdef SPEEDTREE_UPVECTOR_Y
    m_fAzimuth(0.0f),
#else
    m_fAzimuth(180.0f),
#endif
    m_fPitch(-90.0f),
    m_nBaseX(0),
    m_nBaseY(0),
    m_nDeltaX(0),
    m_nDeltaY(0),
    m_nLastX(0),
    m_nLastY(0),
    m_bMovingForward(false),
    m_bMovingBackward(false),
    m_bMovingLeft(false),
    m_bMovingRight(false)
{
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::Advance
//
//  Returns feet / sec speed

bool CMouseNavigation::Advance(float fFrameTime, const CSpeedTreeForest*)
{
    if (m_eMouseButton == BUTTON_LEFT || m_nDeltaX != 0 || m_nDeltaY != 0)
    {
        const float c_fModifierScale = (m_bShiftDown ? c_fSpeedUpScale : 1.0f) * (m_bControlDown ? c_fSlowDownScale : 1.0f);

        // camera continues to move in direction set in MouseMotion()
#ifdef SPEEDTREE_UPVECTOR_Y
        m_afCameraPos[0] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * cosf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        m_afCameraPos[2] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * sinf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        if (!m_bWalking)
            m_afCameraPos[1] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * cosf(idv::DegToRad(m_fPitch));
#else // POS_Z
        m_afCameraPos[0] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * cosf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        m_afCameraPos[1] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * sinf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        if (!m_bWalking)
            m_afCameraPos[2] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * m_nDeltaY * cosf(idv::DegToRad(m_fPitch));
#endif
    }

    const float c_fForwardSpeed = 300.0f;
    if (m_bMovingForward || m_bMovingBackward)
    {
        int nDirection = static_cast<int>(m_bMovingForward) - static_cast<int>(m_bMovingBackward);
        const float c_fModifierScale = (m_bShiftDown ? c_fSpeedUpScale * 1.5f : 1.0f) * (m_bControlDown ? c_fSlowDownScale * 1.5f : 1.0f);

#ifdef SPEEDTREE_UPVECTOR_Y
        m_afCameraPos[0] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * -nDirection * cosf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        m_afCameraPos[2] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * -nDirection * sinf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        if (!m_bWalking)
            m_afCameraPos[1] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * -nDirection * cosf(idv::DegToRad(m_fPitch));
#else // POS_Z
        m_afCameraPos[0] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * nDirection * cosf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        m_afCameraPos[1] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * nDirection * sinf(idv::DegToRad(m_fAzimuth)) * (m_bWalking ? 1.0f : fabs(sinf(idv::DegToRad(m_fPitch))));
        if (!m_bWalking)
            m_afCameraPos[2] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fForwardSpeed * -nDirection * cosf(idv::DegToRad(m_fPitch));
#endif
    }

    const float c_fSideSpeed = c_fForwardSpeed * 0.5f;
    if (m_bMovingRight || m_bMovingLeft)
    {
        int nDirection = static_cast<int>(m_bMovingRight) - static_cast<int>(m_bMovingLeft);
        const float c_fModifierScale = (m_bShiftDown ? c_fSpeedUpScale * 1.5f : 1.0f) * (m_bControlDown ? c_fSlowDownScale * 1.5f : 1.0f);

        // camera continues to move in direction set in MouseMotion()
#ifdef SPEEDTREE_UPVECTOR_Y
        m_afCameraPos[0] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fSideSpeed * nDirection * cosf(idv::DegToRad(m_fAzimuth + 90.0f));
        m_afCameraPos[2] += c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fSideSpeed * nDirection * sinf(idv::DegToRad(m_fAzimuth + 90.0f));
#else // POS_Z
        m_afCameraPos[0] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fSideSpeed * nDirection * cosf(idv::DegToRad(m_fAzimuth + 90.0f));
        m_afCameraPos[1] -= c_fModifierScale * m_fTranslateSpeed * fFrameTime * c_fSideSpeed * nDirection * sinf(idv::DegToRad(m_fAzimuth + 90.0f));
#endif
    }

    return false;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MouseButton

void CMouseNavigation::MouseButton(EMouseButton eButton, bool bPressed, int nX, int nY)
{
    m_eMouseButton = eButton;
    m_abMousePressed[eButton] = bPressed;

    if (bPressed && eButton == BUTTON_LEFT)
    {
        m_nDeltaX = 0;
        m_nDeltaY = 0;
        m_nBaseX = nX;
        m_nBaseY = nY;
    }

    m_nLastX = nX;
    m_nLastY = nY;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MouseMotion

void CMouseNavigation::MouseMotion(int nX, int nY)
{
    const float c_fModifierScale = (m_bShiftDown ? c_fSpeedUpScale : 1.0f) * (m_bControlDown ? c_fSlowDownScale : 1.0f);
    const float c_fDeg2Rad = 57.2957795f;

    if (m_abMousePressed[BUTTON_LEFT])
    {
        m_fAzimuth -= (nX - m_nLastX) * m_fRotateSpeed;
        m_nDeltaY = nY - m_nBaseY;
    }
    else if (m_abMousePressed[BUTTON_MIDDLE])
    {
        const float c_fDeltaAdjust = 1.0f;
        m_fAzimuth -= nX * c_fDeltaAdjust * m_fRotateSpeed;
        m_fPitch += nY * c_fDeltaAdjust * m_fRotateSpeed;
    }
    else if (m_abMousePressed[BUTTON_LEFT])
    {
        m_fAzimuth -= (nX - m_nLastX) * m_fRotateSpeed;
        m_nDeltaY = nY - m_nBaseY;
    }
    else if (m_abMousePressed[BUTTON_RIGHT])
    {
        const float c_fStrafeFactor = 0.5f;
#ifdef SPEEDTREE_UPVECTOR_Y
        m_afCameraPos[1] -= nY * c_fModifierScale * m_fTranslateSpeed * 0.5f;
        m_afCameraPos[0] += nX * c_fModifierScale * m_fTranslateSpeed * 0.5f * c_fStrafeFactor * cosf((90.0f - m_fAzimuth) / c_fDeg2Rad);
        m_afCameraPos[2] += nX * c_fModifierScale * m_fTranslateSpeed * 0.5f * c_fStrafeFactor * sinf((90.0f - m_fAzimuth) / c_fDeg2Rad);
#else
        m_afCameraPos[2] -= nY * c_fModifierScale * m_fTranslateSpeed * 0.5f;
        m_afCameraPos[0] -= nX * c_fModifierScale * m_fTranslateSpeed * 0.5f * c_fStrafeFactor * cosf((m_fAzimuth + 90.0f) / c_fDeg2Rad);
        m_afCameraPos[1] -= nX * c_fModifierScale * m_fTranslateSpeed * 0.5f * c_fStrafeFactor * sinf((m_fAzimuth + 90.0f) / c_fDeg2Rad);
#endif
    }

    m_nLastX = nX;
    m_nLastY = nY;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::GetCameraTransform

const float* CMouseNavigation::GetCameraTransform(void)
{
    m_cTransform.LoadIdentity( );

#ifdef SPEEDTREE_UPVECTOR_Y
    m_cTransform.Rotate(m_fPitch + 90.0f, 'x');
    m_cTransform.Rotate(90.0f - m_fAzimuth, 'y');
#else // POS_Z
    m_cTransform.Rotate(m_fPitch, 'x');
    m_cTransform.Rotate(90.0f - m_fAzimuth, 'z');
#endif

#ifndef SPEEDTREE_WORLD_TRANSLATE
    m_cTransform.Translate(-m_afCameraPos[0], -m_afCameraPos[1], -m_afCameraPos[2]);
#endif

#ifdef SPEEDTREE_LEFT_HANDED_COORDS
    m_cTransform.m_afData[0][2] = -m_cTransform.m_afData[0][2];
    m_cTransform.m_afData[1][2] = -m_cTransform.m_afData[1][2];
    m_cTransform.m_afData[2][2] = -m_cTransform.m_afData[2][2];
    m_cTransform.m_afData[3][2] = -m_cTransform.m_afData[3][2];
#endif

    return reinterpret_cast<float*>(m_cTransform.m_afData);
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MoveForward

void CMouseNavigation::MoveForward(bool bGo)
{
    m_bMovingForward = bGo;
    m_nDeltaY = 0;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MoveBackward

void CMouseNavigation::MoveBackward(bool bGo)
{
    m_bMovingBackward = bGo;
    m_nDeltaY = 0;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MoveLeft

void CMouseNavigation::MoveLeft(bool bGo)
{
    m_bMovingLeft = bGo;
    m_nDeltaY = 0;
}


///////////////////////////////////////////////////////////////////////  
//  CMouseNavigation::MoveRight

void CMouseNavigation::MoveRight(bool bGo)
{
    m_bMovingRight = bGo;
    m_nDeltaY = 0;
}

