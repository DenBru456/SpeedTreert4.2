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
#include <string.h>
#include "IdvVectorMath.h"
#include "SpeedTreeForest.h"


///////////////////////////////////////////////////////////////////////  
//  CNavigationBase
//
//  Geared mostly for terrain-style navigation, not object inspection

class CNavigationBase  
{
public: 
        enum EMouseButton
        {
            BUTTON_NONE, BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT, BUTTON_COUNT
        };

                        CNavigationBase( );
virtual                 ~CNavigationBase( );

virtual bool            Advance(float fFrameTime, const CSpeedTreeForest* pForest);
virtual float           GetAzimuth(void) const              { return 0.0f; }
virtual const float*    GetCameraPos(void) const            { return m_afCameraPos; }
virtual const float*    GetCameraTransform(void) = 0;
virtual void            SetCameraPos(const float afPos[3])  { memcpy(m_afCameraPos, afPos, 3 * sizeof(float)); }
virtual void            MouseButton(EMouseButton eButton, bool bPressed, int nX, int nY);
virtual void            MouseMotion(int nX, int nY);
virtual void            SetSpeedScales(float fTranslate = -1.0f, float fRotate = -1.0f);
virtual void            SetShiftKeyState(bool bDown)        { m_bShiftDown = bDown; }
virtual void            SetControlKeyState(bool bDown)      { m_bControlDown = bDown; }

virtual void            MoveForward(bool bGo = true)        { st_unreferenced_parameter(bGo); }
virtual void            MoveBackward(bool bGo = true)       { st_unreferenced_parameter(bGo); }
virtual void            MoveLeft(bool bGo = true)           { st_unreferenced_parameter(bGo); }
virtual void            MoveRight(bool bGo = true)          { st_unreferenced_parameter(bGo); }

virtual void            ToggleWalking(void)                 { m_bWalking = !m_bWalking; }

virtual bool            IsButtonDown(EMouseButton eButton)  { return m_abMousePressed[static_cast<int>(eButton)]; } 

protected:
        // orientation
        float           m_afCameraPos[4];
        idv::Transform  m_cTransform;
        
        // modifiers
        bool            m_bShiftDown;
        bool            m_bControlDown;
        bool            m_bWalking;

        // speeds
        float           m_fTranslateSpeed;
        float           m_fRotateSpeed;

        // mouse buttons
        EMouseButton    m_eMouseButton;
        bool            m_abMousePressed[BUTTON_COUNT];

};

