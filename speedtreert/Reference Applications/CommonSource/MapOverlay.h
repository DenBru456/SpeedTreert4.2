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

#include "SpeedTreeCullEngine.h"
#include "SpeedTreeForest.h"


///////////////////////////////////////////////////////////////////////  
//  class CMapOverlay declaration

class CMapOverlay
{
public:
                                CMapOverlay( );

        // init
        bool                    Init(const st_string& strResourcePath);

        // render
        void                    Draw(const st_vector_forestp& vForests,
                                     unsigned long ulRenderBitVector,
                                     const float afExtents[6],
                                     float fZoomFactor,
                                     unsigned int uiScreenWidth,
                                     unsigned int uiScreenHeight);

        // other
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        void                    OnResetDevice(void)         { m_cEffect.OnResetDevice( ); }
        void                    OnLostDevice(void)          { m_cEffect.OnLostDevice( ); }
#endif

private:
        void                    SetupProjection(const float afExtents[6],
                                                CSpeedTreeForest* pFrustumForest,
                                                float fZoomFactor,
                                                unsigned int uiScreenWidth,
                                                unsigned int uiScreenHeight);
        void                    DrawBackground(const float afExtents[6]);
        void                    DrawGrid(const CSpeedTreeForest* pForest, const float afExtents[6], float fOpacity = 1.0f);
        void                    DrawFrustum(const idv::Vec3 acFrustumPoints[5], const float afFrustumMin[3], const float afFrustumMax[3]);
        void                    DrawActiveCells(const CSpeedTreeForest* pForest, const float afExtents[6], float fOpacity = 1.0f);
        void                    DrawBillboardTrees(const CSpeedTreeForest* pForest);
        void                    DrawMeshTrees(CSpeedTreeForest* pForest);
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
        void                    DrawLocalWindTrees(CSpeedTreeForest* pForest);
        void                    DrawLocalWindSources(const st_vector_windsource& vSources);
#endif

        int                     CheckForOverflow(int nNumPoints);

        // shader vars
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
        CIdvEffect              m_cEffect;
#endif
        CIdvTechnique           m_cTechnique;
        CIdvConstant            m_conWorldViewProjectionMatrix;
        CIdvConstant            m_conColor;

        // geometry
        CIdvInterleavedBuffer   m_cVertexBuffer;
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CMapOverlay>
DefineAllocator(st_allocator_map_overlay);
typedef std::vector<CMapOverlay, st_allocator_map_overlay<CMapOverlay> > st_vector_map_overlay;


#endif // SPEEDTREE_EXTRAS