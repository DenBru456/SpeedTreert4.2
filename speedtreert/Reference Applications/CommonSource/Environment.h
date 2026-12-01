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

#ifdef SPEEDTREE_EXTRAS
#include "IdvOpenGL.h"
#include "IdvTexture.h"
#include "IdvGeometryBuffer.h"
#include "IdvShaderManager.h"
#include "LocalWindEngine.h"


// forward references
class CSpeedTreeCullEngine;


///////////////////////////////////////////////////////////////////////  
//  class CEnvironment
//
//  Used to render graphics elements that aren't part of the forest like
//  the ground and wind icons.

class CEnvironment
{
public:
                                CEnvironment( );
virtual                         ~CEnvironment( );

        bool                    IsInitialized(void) const;
        bool                    Init(const st_string& strShaderPath,    // path holding the shader files 
                                     float fFogStart, 
                                     float fFogEnd,
                                     const float afFogColor[3],
                                     float fGroundRepeat);
        void                    DrawGround(const float afExtents[6]);
#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        void                    DrawWindIcons(float fTime, const st_vector_windsource& vSources, const float afModelviewMatrix[16]);
#endif

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        void                    OnResetDevice(void)                 { m_cEffect.OnResetDevice( ); }
        void                    OnLostDevice(void)                  { m_cEffect.OnLostDevice( ); }
#endif

#ifdef SPEEDTREE_WORLD_TRANSLATE
        void                    AdjustModelviewMatrix(const float afCameraPos[3], const float afProjection[16], const float afModelview[16]);
        void                    RestoreModelviewMatrix(void);
#endif

private:
        bool                    LoadShaders(const st_string& strShaderFile);
        void                    InitGround(void);
#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        void                    InitWindIcons(void);
        void                    DrawSingleWindIcon(void);
#endif

        // ground geometry
        CIdvTexture             m_texGround;                        // grid texture (alpha plane is used)
        CIdvInterleavedBuffer   m_cGroundGeometry;                  // dynamic buffer used for moving ground
        int                     m_nNumVerts;                        // total size of the geometry buffer

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        // wind icon geometry
        CIdvTexture             m_texWindIcon;
        CIdvImmediateModeBuffer m_cWindIconGeometry;
#endif

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
        CIdvEffect              m_cEffect;                          // ground shader (effect)
#endif
        // ground 
        CIdvTechnique           m_cGroundTechnique;                 // ground shader (specific ground technique)
        CIdvConstant            m_conGroundColor;                   // shader var: ground modulated color
        CIdvConstant            m_conGroundTexture;                 // shader var: ground texture

#if defined(SPEEDTREE_LOCAL_WIND_EFFECTS) && defined(SPEEDTREE_LOCAL_WIND_DEMO)
        // wind icons
        CIdvTechnique           m_cWindIconTechnique;
        CIdvConstant            m_conWindIconTexture;
        CIdvConstant            m_conWindIconBillboardMatrix;
        CIdvConstant            m_conWindIconScale;
        CIdvConstant            m_conWindIconPos;
        CIdvConstant            m_conWindIconColor;
#endif

        // shared constants
        CIdvConstant            m_conWorldViewProjectionMatrix;     // shader var: mirrors the world/projection matrix from the forest
        CIdvConstant            m_conFogColor;                      // shader var: mirrors forest fog color
        CIdvConstant            m_conFogParams;                     // shader var: mirrors forest fog params

        // fog parameters
        float                   m_fFogStart;
        float                   m_fFogEnd;
        idv::Vec3               m_cFogColor;

#ifdef SPEEDTREE_WORLD_TRANSLATE
        float                   m_afModelviewProjectionHold[16];
#endif
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CEnvironment>
DefineAllocator(st_allocator_environment);
typedef std::vector<CEnvironment, st_allocator_environment<CEnvironment> > st_vector_environment;

#endif // SPEEDTREE_EXTRAS