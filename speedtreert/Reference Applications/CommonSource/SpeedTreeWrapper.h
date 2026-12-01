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
#include "SpeedTreeRT.h"
#include "SpeedTreeBillboard.h"
#include "IdvTexture.h"
#include "IdvMaterial.h"
#include "IdvGeometryBuffer.h"
#include "stl_vector.h"
#include "SpeedTreeMemory.h"


///////////////////////////////////////////////////////////////////////  
//  Forward references

class CSpeedTreeInstance;
class CIdvConstant;


///////////////////////////////////////////////////////////////////////  
//  Constants
//
//  These two constants are used to override the corresponding values in the SpeedWind
//  .ini files.  The line in the .ini file normally looks like this:
//
//      NumWindMatricesAndLeafAngles 6 8

const int c_nNumWindMatricesPerSource = 6;
const int c_nNumLeafAnglesPerSource = 8;


///////////////////////////////////////////////////////////////////////  
//  class CSpeedTreeWrapper declaration

class CSpeedTreeWrapper : public CSpeedTreeRT
{
public:
                                            CSpeedTreeWrapper( );
virtual                                     ~CSpeedTreeWrapper( );

        // construction
        st_string                           LoadSptFile(const char* pSptFilename, unsigned int nSeed = 1, float fSize = -1.0f, float fSizeVariance = -1.0f);
        void                                MakeInstance(CSpeedTreeInstance* pInstance);
        float                               SideCullRadius(void) const                  { return m_fSideCullRadius; }
        float                               HeightCullRadius(void) const                { return m_fHeightCullRadius; }
        const st_string&                    GetName(void) const                         { return m_strName; }

        // textures
        const CIdvTexture&                  GetBranchMap(ETextureLayers eLayer) const   { st_assert(eLayer >= 0 && eLayer < CSpeedTreeRT::TL_SHADOW); return m_texBranchMaps[eLayer]; }

        // lighting
        const CIdvMaterial&                 GetBranchMaterial(void) const               { return m_cBranchMaterial; }
        const CIdvMaterial&                 GetFrondMaterial(void) const                { return m_cFrondMaterial; }
        const CIdvMaterial&                 GetLeafMaterial(void) const                 { return m_cLeafMaterial; }
        const SLightShaderParams&           GetLightScales(void) const                  { return m_sLightScalars; }

        // wind
        float                               GetLeafRockScalar(void) const               { return m_fLeafRockScalar; }
        float                               GetLeafRustleScalar(void) const             { return m_fLeafRustleScalar; }
        CSpeedWind*                         GetGeneralWind(void)                        { return &m_cGeneralWind; }
        void                                AdvanceSpeedWind(float fTime);

        void                                UploadWindMatrices(const CIdvConstant& pMatrices, const CSpeedTreeInstance* pInstance = NULL) const;
        void                                UploadLeafWindAngles(const CIdvConstant& pLeafAngles, const CSpeedTreeInstance* pInstance = NULL) const;

        // geometry
        struct SDrawData
        {
            SDrawData( ) :
                // branches
                m_nBranchVertexDataStart(-1),
                m_pBranchIndexDataStart(NULL),
                m_pBranchStripLengths(NULL),
                // fronds
                m_nFrondVertexDataStart(-1),
                m_pFrondIndexDataStart(NULL),
                m_pFrondStripLengths(NULL),
                // leaves
                m_nLeafNumLods(0),
                m_pLeafCardVertexDataStart(NULL),
                m_pLeafCardVertexDataLengths(NULL),
                m_nLeafMeshVertexDataStart(-1),
                m_pLeafMeshIndexDataStart(NULL),
                m_pLeafMeshTriListLengths(NULL),
                // billboards
                m_pTexCoords360(NULL),
                m_nNum360Billboards(0)
            {
            }
virtual     ~SDrawData( )
            {
                st_delete_array<int>(m_pBranchIndexDataStart, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pBranchStripLengths, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pFrondIndexDataStart, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pFrondStripLengths, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pLeafCardVertexDataStart, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pLeafCardVertexDataLengths, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pLeafMeshIndexDataStart, "CSpeedTreeWrapper::int[]");
                st_delete_array<int>(m_pLeafMeshTriListLengths, "CSpeedTreeWrapper::int[]");
                st_delete_array<float>(m_pTexCoords360, "CSpeedTreeWrapper::float[]");
            }

            // branches
            int                             m_nBranchVertexDataStart;
            int*                            m_pBranchIndexDataStart;
            int*                            m_pBranchStripLengths;

            // fronds
            int                             m_nFrondVertexDataStart;
            int*                            m_pFrondIndexDataStart;
            int*                            m_pFrondStripLengths;

            // leaves
            int                             m_nLeafNumLods;
            // cards
            int*                            m_pLeafCardVertexDataStart;
            int*                            m_pLeafCardVertexDataLengths;
            // meshes
            int                             m_nLeafMeshVertexDataStart;
            int*                            m_pLeafMeshIndexDataStart;
            int*                            m_pLeafMeshTriListLengths;

            // billboards
            float*                          m_pTexCoords360;
            int                             m_nNum360Billboards;
        };

        void                                SetupBranchGeometry(CIdvTightlyPackedBuffer& cBuffer);
        void                                SetupFrondGeometry(CIdvTightlyPackedBuffer& cBuffer);
        void                                SetupLeafCardGeometry(CIdvTightlyPackedBuffer& cGeometry);
        void                                SetupLeafMeshGeometry(CIdvTightlyPackedBuffer& cGeometry);
        void                                SetupBillboardGeometry(int nTexCoordsTableOffset);
        void                                GetTriangleCounts(int& nBranch, int& nFrond, int& nLeaves) const;

        const SDrawData&                    GetDrawData(void) const                     { return m_sDrawData; }
        SSpeedTreeBillboard&                GetVertBillboardBuffer(void)                { return m_cVertBillboardVertices; }
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        SSpeedTreeBillboard&                GetHorzBillboardBuffer(void)                { return m_cHorzBillboardVertices; }
        const SGeometry::SHorzBillboard&    GetHorzBillboard(void) const                { return m_sHorzBillboard; }
        bool                                HasHorzBillboard(void) const                { return m_sHorzBillboard.m_pCoords != NULL; }
#endif

        int                                 SortIndex(void) const                       { return m_nSortIndex; }
        void                                SetSortIndex(int nIndex)                    { m_nSortIndex = nIndex; }

        bool                                HasBranchGeometry(void) const               { return m_bHasBranchGeometry; }
        bool                                HasFrondGeometry(void) const                { return m_bHasFrondGeometry; }
        bool                                HasLeafCardGeometry(void) const             { return m_bHasLeafCardGeometry; }
        bool                                HasLeafMeshGeometry(void) const             { return m_bHasLeafMeshGeometry; }
        bool                                BranchesReceiveShadows(void) const          { return m_bBranchesReceiveShadows; }
        bool                                FrondsReceiveShadows(void) const            { return m_bFrondsReceiveShadows; }

#ifdef SPEEDTREE_BRANCH_FADING
        float                               BranchFadeDistance(void) const              { return m_fBranchFadeDistance; }
        float                               FrondFadeDistance(void) const               { return m_fFrondFadeDistance; }
#endif

private:
        bool                                InitSpeedWind(void);
        void                                ComputeCullRadius(void);
        void                                LoadTextures(const st_string& strTexturePath);
        void                                FillMissingTexcoords(CIdvTightlyPackedBuffer& cBuffer, const st_string& strLayerName, int nLayer, int nNumCoords, int nNumVerts);

        st_string                           m_strName;                  // filename of the SPT used to create the wrapper class

        // textures
        CIdvTexture                         m_texBranchMaps[CSpeedTreeRT::TL_NUM_TEX_LAYERS]; // texture for each layer

        // lighting materials (simple diffuse, ambient, etc. colors)
        CIdvMaterial                        m_cBranchMaterial;          // lighting material for branch geometry (diffuse & ambient)
        CIdvMaterial                        m_cFrondMaterial;           // lighting material for frond geometry (diffuse & ambient)
        CIdvMaterial                        m_cLeafMaterial;            // lighting material for leaf geometry (diffuse & ambient)
        SLightShaderParams                  m_sLightScalars;            // values controlled in SpeedTreeCAD for adjusting overall brightness

        // geometry
        SDrawData                           m_sDrawData;                // reference points for unified forest VBs and IBs for this wrapper object
        float                               m_fSideCullRadius;          // spherical culling algorithms are used - this radius will encompass the tree
        float                               m_fHeightCullRadius;        // spherical culling algorithms are used - this radius will encompass the tree
        SSpeedTreeBillboard                 m_cVertBillboardVertices;   // used as a template for updating vertical (standard) billboards of this type tree
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        SSpeedTreeBillboard                 m_cHorzBillboardVertices;   // used as a template for updating horizontal billboards of this type tree
        SGeometry::SHorzBillboard           m_sHorzBillboard;           // copy of the static horizontal billboard data from RT
#endif
        bool                                m_bHasBranchGeometry;       // used to avoid expensive context switches if possible
        bool                                m_bHasFrondGeometry;        // used to avoid expensive context switches if possible
        bool                                m_bHasLeafCardGeometry;     // used to avoid expensive context switches if possible
        bool                                m_bHasLeafMeshGeometry;     // used to avoid expensive context switches if possible
        bool                                m_bBranchesReceiveShadows;  // used to avoid shadow texture bleed onto branches that don't receive shadows
        bool                                m_bFrondsReceiveShadows;    // used to avoid shadow texture bleed onto fronds that don't receive shadows
#ifdef SPEEDTREE_BRANCH_FADING
        float                               m_fBranchFadeDistance;
        float                               m_fFrondFadeDistance;
#endif
        int                                 m_nBranchTriCount;
        int                                 m_nFrondTriCount;
        int                                 m_nLeafTriCount;

        // wind
        CSpeedWind                          m_cGeneralWind;
        st_vector_cfloat_p                  m_vWindMatrices;            // vector of float pointers storing wind matrices for each matrix defined by SpeedWind
        st_vector_float                     m_vWindRustleAngles;        // table of leaf rustle angles shared by all base trees
        st_vector_float                     m_vWindRockAngles;          // table of leaf rock angles shared by all base trees
mutable st_vector_float                     m_vLeafAngleUploadTable;    // used as a repository to batch shader constant uploads
        float                               m_fLeafRockScalar;          // one rock/rustle table is uploaded for all trees, these values help
        float                               m_fLeafRustleScalar;        // scale the table up or down to how the tree was tuned in CAD

        int                                 m_nSortIndex;               // helps sort instances by base tree type to avoid redundant context switches
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<CSpeedTreeWrapper*>
DefineAllocator(st_allocator_stwrapper_p);
typedef std::vector<CSpeedTreeWrapper*, st_allocator_stwrapper_p<CSpeedTreeWrapper*> > st_vector_stwrapper_p;

