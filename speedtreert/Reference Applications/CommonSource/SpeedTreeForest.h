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
#include "SpeedTreeInstance.h"
#include "IdvGeometryBuffer.h"
#include "SpeedTreeCullEngine.h"
#include "IdvTexture.h"
#include "IdvShaderManager.h"
#include "SpeedTreeWrapper.h"
#include "IdvGeometryBuffer.h"
#include "SpeedTreeMemory.h"
#include "SpeedTreePlacement.h"
#include "Environment.h"
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
#include "LocalWindEngine.h"
#endif


// forward references
class CSpeedTreeInstance;
class CSpeedTreeWrapper;


///////////////////////////////////////////////////////////////////////  
//  class CSpeedTreeForest declaration

class CSpeedTreeForest
{
public:
        enum EDrawFlags
        {
            BRANCHES    = (1 << 0),
            LEAVES      = (1 << 1),
            FRONDS      = (1 << 2),
            BILLBOARDS  = (1 << 3),
            ALL         = ((1 << 4) - 1)
        };

        struct SDrawStats
        {
                        SDrawStats( )
                        {
                            Reset( );
                        }

            void        Reset(void)
            {
                m_nNumTrianglesDrawn = 0;
                m_nNumDrawCalls = 0;
                m_nNumBBs = 0;
                m_nNum3DTrees = 0;
                m_nBufferBinds = 0;
                m_fUpdateTime = 0.0f;
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
                m_nNumLocallyComputedTrees = 0;
                m_fLocalComputeTime = 0.0f;
#endif
            }

            int         m_nNumTrianglesDrawn;
            int         m_nNumDrawCalls;
            int         m_nNumBBs;
            int         m_nNum3DTrees;
            int         m_nBufferBinds;
            float       m_fUpdateTime;
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
            int         m_nNumLocallyComputedTrees;
            float       m_fLocalComputeTime;
#endif
        };

                                            CSpeedTreeForest( );
virtual                                     ~CSpeedTreeForest( );

        // forest population
        bool                                PopulateFromStfFile(const char* pFilename);
        bool                                PopulateRandomly(const float afExtents[6], const st_vector_string& vSptFiles, int nNumTrees, float fRandomScaleMin = 0.7f, float fRandomScaleMax = 1.5f);
        bool                                PopulateManually(const st_vector_treetype& vBaseTrees, const st_vector_vector_treeinstance& vInstances, const idv::Region& cExtents = idv::Region( ));
        
        // rendering
        void                                Draw(unsigned int uiFlagVector, bool bInitRenderStates = false);
        const SDrawStats&                   GetDrawStats(void) const                            { return m_sDrawStats; }

        // wind
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
        void                                SetLocalWindSources(const st_vector_windsource& vSources) { m_cLocalWindEngine.SetSources(vSources); }
        void                                GetLocalWindSources(st_vector_windsource& vSources) { m_cLocalWindEngine.GetSources(vSources); }
        void                                PreCacheLocalSpeedWindProfiles(const st_vector_string& vSourceFilenames);
#endif
        void                                SetGlobalWind(const float afDir[3], float fStrength);

        // configuration
        void                                SetShaderPath(const st_string& strPath)             { m_strShaderPath = strPath; }
        void                                SetSpeedDefaultWindFile(const st_string& strFilename) { m_strSpeedWindFile = strFilename; }
        void                                SetLighting(const float afLightDir[3], const float afLightColor[3], float fLightScale = 1.0f);
        void                                SetFogParams(float fStart, float fEnd, const float afColor[3]);
        void                                SetGroundRepeat(float fRepeat)                      { m_fGroundRepeat = fRepeat; }
        void                                Advance(float fTime, bool bAdvanceSources); // in seconds
        void                                ToggleAlphaTesting(void)                            { m_bAlphaTesting = !m_bAlphaTesting; }
        void                                ToggleWireframe(void)                               { m_bWireframe = !m_bWireframe; }
        void                                ToggleNormalMapping(void)                           { m_bNormalMapping = !m_bNormalMapping; }
        void                                ToggleVisibility(void)                              { m_bVisible = !m_bVisible; }

        // directx only
#ifdef SPEEDTREE_DIRECTX9
        void                                OnResetDevice(void);
        void                                OnLostDevice(void);
#endif

        // queries
        const float*                        Extents(void) const                                 { return m_afExtents; }
        int                                 NumTrees(void) const                                { return int(m_vAllTrees.size( )); }
        int                                 NumBaseTrees(void) const                            { return int(m_vBaseTrees.size( )); }
        bool                                IsVisible(void) const                               { return m_bVisible; }
        const st_vector_stinstance&         GetAllTrees(void) const                             { return m_vAllTrees; }

        // camera-related
        void                                UpdateCamera(const float afCameraPos[3], const float afProjectionMatrix[16], const float afModelviewMatrix[16], bool bOverride = false);
        void                                SetProjection(float fAspectRatio, float fFieldOfView, float fFarClip); // FOV in degrees
        void                                SetLodDistances(float fNear, float fFar)            { m_cCullEngine.SetLodDistances(fNear, fFar); }
        void                                ForceCameraUpdate(void);
        void                                GetFrustumExtents(float afExtents[6]);

        // other
static  void                                PrintVersion(void);
static  void                                PrintKeys(void);
static  void                                PrintMouseControls(void);
        void                                PrintSpeedTreeModels(bool bVerbose) const;

        void                                SpinTrees(float fAngleInc);

#ifdef SPEEDTREE_EXTRAS
        friend class CMapOverlay;
#endif

private:
        void                                InitRenderStates(void);
        bool                                InitGraphics(const st_string& strResourcePath);
        void                                BuildBillboardTexcoordsTable(void);

        void                                AddInstance(CSpeedTreeInstance* pTree);
        void                                AddBaseTree(CSpeedTreeWrapper* pTree);
        void                                InitInstanceBuffers(void);
        void                                UploadBillboardData(bool bLeaves, int nPass = 0);
        void                                UploadLeafWindAngles(const CIdvConstant& cParameter);

        void                                DrawBranches(void);
        void                                DrawBranchesWithInstancing(void);
        void                                DrawFronds(void);
        void                                DrawLeafCards(void);
        void                                DrawLeafMeshes(void);
        void                                DrawVertBillboards(int nPass);
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        void                                DrawHorzBillboards(void);
#endif

        // helpful diagnostic tools
        void                                DrawCells(void);
        void                                DrawCullRadii(void);

        void                                LoadTextures(const st_string& strTexturePath);
        bool                                LoadShaders(void);
        void                                AdjustExtents(float x, float y, float z);
        void                                UploadLightAdjustment(void);
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
        bool                                AdjustSelfShadow(bool bGeometryReceivesShadow);
#endif
        void                                ResolveCompositeTextureFilenames(const st_string& strPath, st_string strCompositeLeafAndFrond[2], st_string strCompositeBB[2], st_string& strCompositeShadow);
        bool                                VerifyShaderFiles(void) const;

        // tree containers
        st_vector_stwrapper_p               m_vBaseTrees;                   // stores the base trees (SPT files) defining a forest (typically 8-12 trees)
        st_vector_stinstance                m_vAllTrees;                    // stores every instance in the forest, sorted by base tree type

        float                               m_afExtents[6];                 // [0-2] = min (xyz), [3-5] = max (xyz)
        float                               m_afLastModelviewMatrix[16];    // stores the modelview and projection matrices in order to determine if
        float                               m_afLastProjectionMatrix[16];   // the camera has actually changes in order to perform another cull
        float                               m_afLastCameraPos[3];

        // lighting
        float                               m_afLightDir[3];                // (xyz) normalized light direction
        float                               m_afLightColor[3];              // (rgb) light color (each component is in range [0,1])
        float                               m_fLightScale;                  // allows global scaling of overall scene lighting

        // geometry
        CIdvTightlyPackedBuffer             m_cBranchGeometry;              // stores the branch geometry for all base trees in a single VB/IB pair
        CIdvTightlyPackedBuffer             m_cFrondGeometry;               // stores the frond geometry for all base trees in a single VB/IB pair
        CIdvTightlyPackedBuffer             m_cLeafCardGeometry;            // stores the leaf card geometry for all base trees in a single VB
        CIdvTightlyPackedBuffer             m_cLeafMeshGeometry;            // stores the leaf mesh geometry for all base trees in a single VB/IB pair

        // textures
        CIdvTexture                         m_texLeavesAndFronds[CSpeedTreeRT::TL_NUM_TEX_LAYERS];  // leaf/frond composite texture for all supported layers (CAD exported)
        CIdvTexture                         m_texBillboards[CSpeedTreeRT::TL_NUM_TEX_LAYERS];       // billboard composite texture for all supported layers (CAD exported)
        CIdvTexture                         m_texSelfShadow;                // shared composite self-shadow, cast onto branch and frond geometry (CAD exported)
        CIdvTexture                         m_texWhite;                     // used in place of missing textures
        CIdvTexture                         m_texNoDetail;                  // white with black alpha plane, used in place of missing detail texture layers
        CIdvTexture                         m_texFlatNormalMap;             // used when normal mapping effect is disabled
        st_vector_float                     m_v360TexCoordTable;            // single table that stores the texcoords into composite billboard map for all of the
                                                                            // base trees in the forest

        // render parameters/flags
        float                               m_fFogStart;                    // distance that linear fog begins
        float                               m_fFogEnd;                      // distance that linear fog ends and continues
        float                               m_afFogColor[3];                // (rgb) fog color (each component is in range [0,1])
        bool                                m_bSelfShadowBound;             // used to track when self shadow is bound/unbound when base tree doesn't accept self shadows
        bool                                m_b360BillboardsSupported;      // true if loaded SPT files have 360-degree billboards, false otherwise
        bool                                m_bAlphaTesting;                // used to toggle alpha testing (debug)
        bool                                m_bWireframe;                   // used to toggle render mode
        bool                                m_bNormalMapping;               // used to toggle normal mapping
        bool                                m_bVisible;                     // used to toggle visibility when multiple forests are drawn
        float                               m_fGroundRepeat;

        // render utilities/data
        CSpeedTreeCullEngine                m_cCullEngine;                  // culling object used to determine visibility and LOD
        SDrawStats                          m_sDrawStats;                   // tracking the render stats for the forest

        // wind
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
        CLocalWindEngine                    m_cLocalWindEngine;
        bool                                m_bAnyLocalSourcesActive;
#endif
        st_string                           m_strSpeedWindFile;             // stores SpeedWind filename, set by application
        float                               m_fTime;                        // tracks time, used in wind effects (in seconds)

        // shaders
        st_string                           m_strShaderPath;                // stores path to the shaders folder
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
        CIdvEffect                          m_cEffect;                      // abstracts CgFX/HLSL FX effect
#endif
        CIdvTechnique                       m_cBranchTechnique;             // abstracts CgFX/HLSL FX technique for branch geometry
        CIdvTechnique                       m_cFrondTechnique;              // abstracts CgFX/HLSL FX technique for frond geometry
        CIdvTechnique                       m_cLeafCardTechnique;           // abstracts CgFX/HLSL FX technique for leaf card geometry
        CIdvTechnique                       m_cLeafMeshTechnique;           // abstracts CgFX/HLSL FX technique for leaf mesh geometry
        CIdvTechnique                       m_cBillboardTechniques[2];      // abstracts CgFX/HLSL FX technique for vertical billboard geometry
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        CIdvTechnique                       m_cHorzBillboardTechnique;      // abstracts CgFX/HLSL FX technique for horizontal billboard geometry
#endif

        // all constants below correspond one-to-one with shader constants defined
        // SpeedTree.fx and associated files

        // effect constants (shared by one or more geometry type)
        CIdvConstant                        m_conWorldViewProjectionMatrix;
        CIdvConstant                        m_conTreePos;
        CIdvConstant                        m_conTreeRotationTrig;
        CIdvConstant                        m_conWindMatrices;
        CIdvConstant                        m_conWindMatrixOffset;
        CIdvConstant                        m_conLightDir;
        CIdvConstant                        m_conLightColor;
        CIdvConstant                        m_conLightColor_PS;
        CIdvConstant                        m_conAmbientMaterial;
        CIdvConstant                        m_conDiffuseMaterial;
        CIdvConstant                        m_conAmbientScale;
        CIdvConstant                        m_conDiffuseScale;
#ifdef SPEEDTREE_SELF_SHADOW_LAYER
        CIdvConstant                        m_conSelfShadowMap;
#endif
        CIdvConstant                        m_conDiffuseCompositeLeafMap;
        CIdvConstant                        m_conNormalCompositeLeafMap;
        CIdvConstant                        m_conCameraAngles;
        CIdvConstant                        m_conCameraAzimuthTrig;
        CIdvConstant                        m_conFogColor;
        CIdvConstant                        m_conFogParams;
#ifdef SPEEDTREE_BRANCH_FADING
        CIdvConstant                        m_conBranchLodValues;
#endif
#ifdef SPEEDTREE_WORLD_TRANSLATE
        CIdvConstant                        m_conCameraPos;
#endif

        // branch-specific constants
        CIdvConstant                        m_conBranchDiffuseMap;
        CIdvConstant                        m_conBranchNormalMap;
#ifdef SPEEDTREE_BRANCH_DETAIL_LAYER
        CIdvConstant                        m_conBranchDetailMap;
#endif

        // leaf-specific constants
        CIdvConstant                        m_conLeafCardAngles;
        CIdvConstant                        m_conLeafCardAngleScalars;
        CIdvConstant                        m_conLeafMeshAngles;
        CIdvConstant                        m_conLeafMeshAngleScalars;
        CIdvConstant                        m_conLeafLightingAdjust;

        // billboard-specific constants
        CIdvConstant                        m_con360TexCoords;
        CIdvConstant                        m_conSpecialAzimuth[2];
        CIdvConstant                        m_conBillboardDiffuseMap;
        CIdvConstant                        m_conBillboardNormalMap;
        CIdvConstant                        m_conLightAdjustment;
        CIdvConstant                        m_conBBNormals[2];
        CIdvConstant                        m_conBBBinormals[2];
        CIdvConstant                        m_conBBTangents[2];
        CIdvConstant                        m_conHorzBillboardFadeValue;
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CSpeedTreeForest*>
DefineAllocator(st_allocator_vector_forestp);
typedef std::vector<CSpeedTreeForest*, st_allocator_vector_forestp<CSpeedTreeForest*> > st_vector_forestp;

// define vector<vector<CSpeedTreeForest*>>
DefineAllocator(st_allocator_vector_vector_forestp);
typedef std::vector<st_vector_forestp, st_allocator_vector_vector_forestp<st_vector_forestp> > st_vector_vector_forestp;
