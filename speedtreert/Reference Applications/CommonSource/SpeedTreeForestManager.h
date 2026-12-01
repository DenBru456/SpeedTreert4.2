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
#include "IdvGlobal.h"
#include "stl_vector.h"
#include "SpeedTreeMemory.h"
#include "SpeedTreeForest.h"
#include "MapOverlay.h"


///////////////////////////////////////////////////////////////////////  
//  Forward references

class CNavigationBase;
class CAutoCamera;
class CEnvironment;


///////////////////////////////////////////////////////////////////////  
//  class CSpeedTreeForestManager declaration

class CSpeedTreeForestManager
{
public:
        struct SConfig
        {
                                    SConfig( );

            // paths
            st_vector_string        m_vForestFiles;
            st_string               m_strExePath;
            st_string               m_strShaderPath;
            st_string               m_strResourcePath;
            bool                    m_bOverlappingForests;

            // lighting
            float                   m_afLightColor[3];
            float                   m_afLightDir[3];
            float                   m_fLightScale;

            // fog
            float                   m_fFogStart;
            float                   m_fFogEnd;
            float                   m_afFogColor[3];

            // size
            float                   m_fAreaWidth;
            float                   m_fAreaHeight;
            int                     m_nNumTrees;
            float                   m_fNearLod;
            float                   m_fFarLod;
            float                   m_fVisibility;
            float                   m_fRandomScaleMin;
            float                   m_fRandomScaleMax;

            // environment
            float                   m_fGroundRepeat;

            // display
            int                     m_nWindowWidth;
            int                     m_nWindowHeight;
            bool                    m_bFullscreen;
            bool                    m_bForcedResolution;
            float                   m_fFieldOfView;
            bool                    m_bVerbosePrint;
        };

                                    CSpeedTreeForestManager( );
virtual                             ~CSpeedTreeForestManager( );

        // setup functions
        void                        SetConfig(const SConfig& sConfig)   { m_sConfig = sConfig; }
        bool                        LoadForests(const st_vector_string& vForestPaths);
        bool                        PopulateRandomly(const st_string& strForestPath, st_vector_forestp& vSubForests);
        bool                        PopulateFromStfFile(const st_string& strStfFilename, st_vector_forestp& vSubForests);
        bool                        PopulateManually(const st_vector_treetype& vTreeTypes, const st_vector_vector_treeinstance& vTreeInstances);
        void                        GetCameraInfo(idv::Region& cForestExtents, idv::Vec3& cStartPos, float& fSpeedScale) const;
        void                        SetProjection(float fAspectRatio, unsigned int uiScreenWidth, unsigned int uiScreenHeight);

        // render functions
        void                        Advance(float fTime);
        void                        Draw(unsigned long ulRenderBitVector);
        void                        UpdateCamera(const float afCameraPos[3], const float afProjectionMatrix[16], const float afModelviewMatrix[16], bool bOverride = false);
        
        // overlay
#ifdef SPEEDTREE_EXTRAS
        void                        OverlayToggle(void)                 { m_bDrawOverlay = !m_bDrawOverlay; }
        void                        OverlayZoom(float fZoomFactor);
        bool                        OverlayIsActive(void) const         { return m_bDrawOverlay; }
        void                        GroundToggle(void)                  { m_bDrawGround = !m_bDrawGround; }
#endif

        // management of multiple forests
        int                         ActiveForests(st_vector_forestp& vActiveForests);
        void                        ToggleVisibility(int nForestGroupIndex);
        void                        SetActiveGroupIndex(int nIndex);
        int                         GetNumForestGroups(void) const      { return int(m_vForests.size( )); }

        // DirectX
#ifdef SPEEDTREE_DIRECTX9
        void                        OnResetDevice(void);
        void                        OnLostDevice(void);
#endif

        // other
        void                        GetExtents(float afExtents[6], int nForestIndex = -1) const; // -1 = all forests together
        void                        PrintConfig(void) const;
        void                        PrintSpeedTreeModels(bool bVerbose) const;

        // "extras" refers to those things that make the SpeedTree reference application more complete
        // as a standalone example, but will not be part of integration into the client application
#ifdef SPEEDTREE_EXTRAS
        // allocator version
        st_vector_environment       m_vEnvironments;
        st_vector_map_overlay       m_vOverlayMaps;
#endif

private:
        void                        SetForestPreferences(CSpeedTreeForest* pForest) const;

        st_vector_vector_forestp    m_vForests;         
        SConfig                     m_sConfig;
        int                         m_nActiveGroupIndex;
        float                       m_fTime;

#if defined(SPEEDTREE_EXTRAS) || defined(SPEEDTREE_WORLD_TRANSLATE)
        float                       m_afLastModelviewMatrix[16];
        float                       m_afLastProjectionMatrix[16];
        float                       m_afCameraPos[3];
#endif

#ifdef SPEEDTREE_EXTRAS
        bool                        m_bDrawOverlay;
        float                       m_fOverlayZoomFactor;
        bool                        m_bDrawGround;
#endif
};

