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

#include "SpeedTreeCullEngine.h"
#include "SpeedTreeBillboard.h"
#include "UpVector.h"
#include "IdvShaderManager.h"
#include <math.h>
using namespace std;

// constants
#define NO_INSTANCES_FOR_BASE -1


// Rendering billboards in cells that have a mix of 3d trees and billboards (LOD_MIX) is expensive.  
// Each billboard must be fed into a dynamic buffer that's built per-frame, as opposed to the
// all-billboard cells that are static while the cell remains visible.  When rendering
// the individual billboards that are part of the LOD_MIX cells, you can choose between
// culling each of them individually, or drawing them all via brute force, depending on 
// whether your application has more CPU or GPU cycles to spare.
//
// To see the effect of this flag, run the reference application on a dense forest with 
// the flag on and then the flag off.

//#define SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::SCell::SCell

CSpeedTreeCullEngine::SCell::SCell( ) :
    m_nRow(-1),
    m_nCol(-1),
    m_fCullRadius(FLT_MAX),
    m_eCullStatus(CULLED_COMPLETE),
    m_eLodStatus(LOD_MIX),
    m_nNumVertBBs(0),
#ifdef SPEEDTREE_HORZ_BILLBOARDS
    m_nNumHorzBBs(0),
#endif
    m_pBillboardVB(NULL)
{
    // fill with obviously invalid values to tag as uninitialized
    m_afExtents[0] = m_afExtents[1] = m_afExtents[2] = FLT_MAX;
    m_afExtents[3] = m_afExtents[4] = m_afExtents[5] = -FLT_MAX;
    m_afRoughExtents[0] = m_afRoughExtents[1] = m_afRoughExtents[2] = FLT_MAX;
    m_afRoughExtents[3] = m_afRoughExtents[4] = m_afRoughExtents[5] = -FLT_MAX;
    m_afCenter[0] = m_afCenter[1] = m_afCenter[2] = FLT_MAX;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::SVisibleBB

CSpeedTreeCullEngine::SVisibleBB::SVisibleBB( )
    : m_nNumVertBBs(0)
#ifdef SPEEDTREE_HORZ_BILLBOARDS
    , m_nNumHorzBBs(0)
#endif
{
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::CSpeedTreeCullEngine

CSpeedTreeCullEngine::CSpeedTreeCullEngine( ) :
    m_pCells(NULL),
    m_nNumCellRows(-1),
    m_nNumCellCols(-1),
    m_nNumCells(-1),
    m_nNumBaseTrees(-1),
    m_nCurrentBaseIndex(-1),
    m_nCurrentTree(0),
    m_nCurrentCell(0),
    m_fLongestTreeExtent(0.0f),
    m_fAspectRatio(4.0f / 3.0f),
    m_fFieldOfView(40.0f),
    m_fNearPlane(1.0f),
    m_fFarPlane(1000.0f),
    m_fNearLod(300.0f),
    m_fFarLod(1000.0f),
    m_nMaxTreesInOneCell(0),
    m_pStagingBuffer(NULL)
{
    m_iCurrentBillboardCell = m_mBBs.end( );

    m_afForestExtents[0] = m_afForestExtents[1] = m_afForestExtents[2] = FLT_MAX;
    m_afForestExtents[3] = m_afForestExtents[4] = m_afForestExtents[5] = -FLT_MAX;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::~CSpeedTreeCullEngine

CSpeedTreeCullEngine::~CSpeedTreeCullEngine( )
{
    DeleteCells( );
    st_delete_array<unsigned char>(m_pStagingBuffer, "CSpeedTreeCullEngine::unsigned char[]");

    // delete map of render buffers
    for (st_map_cells::iterator iMap = m_mBBs.begin( ); iMap != m_mBBs.end( ); ++iMap)
    {
        CIdvInterleavedBuffer* pBuffer = iMap->first;
        st_delete<CIdvInterleavedBuffer>(pBuffer, "CSpeedTreeCullEngine::CIdvInterleavedBuffer");
    }

    // delete any render buffers on the stack
    int nStackSize = int(m_lBufferList.size( ));
    for (int i = 0; i < nStackSize; ++i)
    {
        st_delete<CIdvInterleavedBuffer>(m_lBufferList.front( ), "CSpeedTreeCullEngine::CIdvInterleavedBuffer");
        m_lBufferList.pop_front( );
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSortByBase

class CSortByBase
{
public:
    bool operator( )(const CSpeedTreeInstance* pLeft, const CSpeedTreeInstance* pRight)
    {
        return (pLeft->InstanceOf( )->SortIndex( ) < pRight->InstanceOf( )->SortIndex( ));
    }
};


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::Cell

inline CSpeedTreeCullEngine::SCell* CSpeedTreeCullEngine::Cell(int nRow, int nCol) const
{ 
    int nCellIndex = nRow * m_nNumCellCols + nCol;
    assert(nCellIndex < m_nNumCells);
    assert(m_pCells); 

    return m_pCells + nCellIndex;
}


///////////////////////////////////////////////////////////////////////  
//  Function: st_sign

inline float st_sign(float fValue)
{
    return fValue < 0.0f ? -1.0f : 1.0f;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::Init

bool CSpeedTreeCullEngine::Init(CSpeedTreeInstance* pTrees, int nNumTrees, int nNumBaseTrees, int nNumCellRows, int nNumCellCols, const idv::Region& cExtents)
{
    bool bSuccess = false;

    // make sure we're working with reasonable values
    if (nNumCellRows > 1 && 
        nNumCellCols > 1 &&
        nNumTrees > 0 && 
        nNumBaseTrees > 0 &&
        pTrees != NULL)
    {
        m_nNumBaseTrees = nNumBaseTrees;

        // allocate cell grid
        m_nNumCellRows = nNumCellRows;
        m_nNumCellCols = nNumCellCols;
        m_nNumCells = m_nNumCellRows * m_nNumCellCols;
        m_pCells = st_new_array<SCell>(m_nNumCells, "CSpeedTreeCullEngine::SCell[]");

        // compute extents of whole forest
        if (cExtents.IsSet( ))
        {
            for (int nAxis = 0; nAxis < 3; ++nAxis)
            {
                m_afForestExtents[nAxis] = cExtents.m_cMin[nAxis];
                m_afForestExtents[nAxis + 3] = cExtents.m_cMax[nAxis];
            }
        }
        else
            ComputeExtents(pTrees, nNumTrees);

        // cell dimensions
        const float c_fCellWidth = (m_afForestExtents[3] - m_afForestExtents[0]) / m_nNumCellCols;
#ifdef SPEEDTREE_UPVECTOR_Y
        const float c_fCellHeight = (m_afForestExtents[5] - m_afForestExtents[2]) / m_nNumCellRows;
#else
        const float c_fCellHeight = (m_afForestExtents[4] - m_afForestExtents[1]) / m_nNumCellRows;
#endif

        // define the cells based on the forest extents
#ifdef SPEEDTREE_UPVECTOR_Y
        float fY = m_afForestExtents[2];
#else
        float fY = m_afForestExtents[1];
#endif
        for (int nRow = 0; nRow < m_nNumCellRows; ++nRow)
        {
            float fX = m_afForestExtents[0];
            for (int nCol = 0; nCol < m_nNumCellCols; ++nCol)
            {
                SCell* pCell = Cell(nRow, nCol);

                // cell's row/col coords
                pCell->m_nRow = nRow;
                pCell->m_nCol = nCol;

                // cell's 2D extents
                pCell->m_afRoughExtents[0] = pCell->m_afExtents[0] = fX;
                pCell->m_afRoughExtents[3] = pCell->m_afExtents[3] = fX + c_fCellWidth;
#ifdef SPEEDTREE_UPVECTOR_Y
                pCell->m_afRoughExtents[2] = pCell->m_afExtents[2] = fY;
                pCell->m_afRoughExtents[5] = pCell->m_afExtents[5] = fY + c_fCellHeight;
#else
                pCell->m_afRoughExtents[1] = pCell->m_afExtents[1] = fY;
                pCell->m_afRoughExtents[4] = pCell->m_afExtents[4] = fY + c_fCellHeight;
#endif

                fX += c_fCellWidth;
            }

            fY += c_fCellHeight;
        }

        // count the number of trees in each cell in order to reserve the right amount of space
        st_vector_int vNumTreesPerCell(nNumCellCols * nNumCellRows, 0); // init each entry to 0
        int nTree = 0;
        for (nTree = 0; nTree < nNumTrees; ++nTree)
        {
            CSpeedTreeInstance* pTree = pTrees + nTree;
            SCell* pCell = PosToCell(pTree->Pos( ));
            ++vNumTreesPerCell[pCell->m_nRow * m_nNumCellCols + pCell->m_nCol];
        }

        // reserve space in each cell
        for (int i = 0; i < int(vNumTreesPerCell.size( )); ++i)
            m_pCells[i].m_vTrees.reserve(vNumTreesPerCell[i]);

        // populate the cells with trees
        m_fLongestTreeExtent = 0.0f;
        for (nTree = 0; nTree < nNumTrees; ++nTree)
        {
            CSpeedTreeInstance* pTree = pTrees + nTree;

            // put the tree in the appropriate cell
            SCell* pCell = PosToCell(pTree->Pos( ));

            // space has been reserve()'d so this will no result in an addition allocation
            pCell->m_vTrees.push_back(pTree);

            // adjust the cell's xy extents to adjust for potential overhang
            float afTreeExtents[6];
            pTree->InstanceOf( )->GetBoundingBox(afTreeExtents);

            // scale extents by instance's scale
            for (int i = 0; i < 6; ++i)
                afTreeExtents[i] *= pTree->Scale( );

            // because the instances are rotated, a tree that hangs far over to one side, rotated 180
            // degrees could cause culling errors.  to combat this, the extents are expanded even further
            float fLargest = st_max(fabs(afTreeExtents[0]), fabs(afTreeExtents[3]));
            afTreeExtents[0] = st_sign(afTreeExtents[0]) * fLargest;
            afTreeExtents[3] = st_sign(afTreeExtents[3]) * fLargest;
#ifdef SPEEDTREE_UPVECTOR_Y
            const int c_nAxis = 2;
#else
            const int c_nAxis = 1;
#endif
            fLargest = st_max(fabs(afTreeExtents[c_nAxis]), fabs(afTreeExtents[c_nAxis + 3]));
            afTreeExtents[c_nAxis] = st_sign(afTreeExtents[c_nAxis]) * fLargest;
            afTreeExtents[c_nAxis + 3] = st_sign(afTreeExtents[c_nAxis + 3]) * fLargest;

            // adjust the cell's extents based on the largest possible tree extents
            pCell->m_afExtents[0] = st_min(pCell->m_afExtents[0], pTree->Pos( )[0] + afTreeExtents[0]);
            pCell->m_afExtents[1] = st_min(pCell->m_afExtents[1], pTree->Pos( )[1] + afTreeExtents[1]);
            pCell->m_afExtents[2] = st_min(pCell->m_afExtents[2], pTree->Pos( )[2] + afTreeExtents[2]);
            pCell->m_afExtents[3] = st_max(pCell->m_afExtents[3], pTree->Pos( )[0] + afTreeExtents[3]);
            pCell->m_afExtents[4] = st_max(pCell->m_afExtents[4], pTree->Pos( )[1] + afTreeExtents[4]);
            pCell->m_afExtents[5] = st_max(pCell->m_afExtents[5], pTree->Pos( )[2] + afTreeExtents[5]);

            // run an exhaustive comparison of this instance's extents against the longest extent of any
            // instance in the forest
#ifdef SPEEDTREE_UPVECTOR_Y
            // corner 0
            float fCornerLength = sqrt(afTreeExtents[0] * afTreeExtents[0] + afTreeExtents[2] * afTreeExtents[2]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 1
            fCornerLength = sqrt(afTreeExtents[3] * afTreeExtents[3] + afTreeExtents[2] * afTreeExtents[2]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 2
            fCornerLength = sqrt(afTreeExtents[3] * afTreeExtents[3] + afTreeExtents[5] * afTreeExtents[5]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 3
            fCornerLength = sqrt(afTreeExtents[0] * afTreeExtents[0] + afTreeExtents[5] * afTreeExtents[5]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
#else
            // corner 0
            float fCornerLength = sqrt(afTreeExtents[0] * afTreeExtents[0] + afTreeExtents[1] * afTreeExtents[1]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 1
            fCornerLength = sqrt(afTreeExtents[3] * afTreeExtents[3] + afTreeExtents[1] * afTreeExtents[1]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 2
            fCornerLength = sqrt(afTreeExtents[3] * afTreeExtents[3] + afTreeExtents[4] * afTreeExtents[4]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
            // corner 3
            fCornerLength = sqrt(afTreeExtents[0] * afTreeExtents[0] + afTreeExtents[4] * afTreeExtents[4]);
            m_fLongestTreeExtent = st_max(fCornerLength, m_fLongestTreeExtent);
#endif
        }

        // with the cells now populated with trees, fill out the rest of the data
        m_nMaxTreesInOneCell = 0;
        for (int nCell = 0; nCell < m_nNumCells; ++nCell)
        {
            SCell* pCell = m_pCells + nCell;

            // init m_vBaseIndices vector
            pCell->m_vBaseIndices.resize(m_nNumBaseTrees);
            for (int nBase = 0; nBase < m_nNumBaseTrees; ++nBase)
                pCell->m_vBaseIndices[nBase] = NO_INSTANCES_FOR_BASE;

            // sort trees by base type to reduce context switches later
            sort(pCell->m_vTrees.begin( ), pCell->m_vTrees.end( ), CSortByBase( ));
            int nCurrentIndex = NO_INSTANCES_FOR_BASE;
            int nNumTrees = int(pCell->m_vTrees.size( ));
            for (int nTree = 0; nTree < nNumTrees; ++nTree)
            {
                int nThisIndex = pCell->m_vTrees[nTree]->InstanceOf( )->SortIndex( );
                if (nCurrentIndex != nThisIndex)
                {
                    st_assert(nThisIndex > NO_INSTANCES_FOR_BASE && nThisIndex < m_nNumBaseTrees);
                    pCell->m_vBaseIndices[nThisIndex] = nTree;
                    nCurrentIndex = nThisIndex;
                }
            }
        
            // center
#ifdef SPEEDTREE_UPVECTOR_Y
            pCell->m_afCenter[0] = 0.5f * (pCell->m_afExtents[0] + pCell->m_afExtents[3]);
            pCell->m_afCenter[2] = 0.5f * (pCell->m_afExtents[2] + pCell->m_afExtents[5]);
            if (pCell->m_vTrees.empty( ))
            {
                pCell->m_afExtents[1] = -1.0f;
                pCell->m_afExtents[4] = 100.0f; 
            }
            pCell->m_afCenter[1] = 0.5f * (pCell->m_afExtents[1] + pCell->m_afExtents[4]);
#else
            pCell->m_afCenter[0] = 0.5f * (pCell->m_afExtents[0] + pCell->m_afExtents[3]);
            pCell->m_afCenter[1] = 0.5f * (pCell->m_afExtents[1] + pCell->m_afExtents[4]);
            if (pCell->m_vTrees.empty( ))
            {
                pCell->m_afExtents[2] = -1.0f;
                pCell->m_afExtents[5] = 100.0f; 
            }
            pCell->m_afCenter[2] = 0.5f * (pCell->m_afExtents[2] + pCell->m_afExtents[5]);
#endif

            // cell's culling radius (a little oversized to compensate for tree overhang)
            pCell->m_fCullRadius = 1.1f * idv::Vec3(pCell->m_afCenter).Distance(idv::Vec3(pCell->m_afExtents + 3));

            // adjust the largest billboard buffer
            m_nMaxTreesInOneCell = st_max(m_nMaxTreesInOneCell, int(pCell->m_vTrees.size( )));
        }

        // allocate the billboard staging buffer to be used to efficiently build and copy
        // all billboard data for a given cell
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        m_pStagingBuffer = st_new_array<unsigned char>(2 * m_nMaxTreesInOneCell * SSpeedTreeBillboard::Size( ), "CSpeedTreeCullEngine::unsigned char[]");
#else
        m_pStagingBuffer = st_new_array<unsigned char>(m_nMaxTreesInOneCell * SSpeedTreeBillboard::Size( ), "CSpeedTreeCullEngine::unsigned char[]");
#endif

        bSuccess = true;
    }

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::CullStatus

inline CSpeedTreeCullEngine::ECullStatus CSpeedTreeCullEngine::CullStatus(SCell* pCell) const
{
    for (int nPlane = 0; nPlane < 6; ++nPlane)
    {
#ifdef SPEEDTREE_WORLD_TRANSLATE
    #ifdef SPEEDTREE_UPVECTOR_Y
        float fDistance = m_afFrustumPlanes[nPlane][0] * (pCell->m_afCenter[0] - m_afCameraPos[0]) + 
                          m_afFrustumPlanes[nPlane][1] * (pCell->m_afCenter[1]) + 
                          m_afFrustumPlanes[nPlane][2] * (pCell->m_afCenter[2] - m_afCameraPos[2]) + 
                          m_afFrustumPlanes[nPlane][3];
    #else
        float fDistance = m_afFrustumPlanes[nPlane][0] * (pCell->m_afCenter[0] - m_afCameraPos[0]) + 
                          m_afFrustumPlanes[nPlane][1] * (pCell->m_afCenter[1] - m_afCameraPos[1]) + 
                          m_afFrustumPlanes[nPlane][2] * (pCell->m_afCenter[2]) + 
                          m_afFrustumPlanes[nPlane][3];
    #endif
#else
        float fDistance = m_afFrustumPlanes[nPlane][0] * pCell->m_afCenter[0] + 
                          m_afFrustumPlanes[nPlane][1] * pCell->m_afCenter[1] + 
                          m_afFrustumPlanes[nPlane][2] * pCell->m_afCenter[2] + 
                          m_afFrustumPlanes[nPlane][3];
#endif
        if (fDistance < -pCell->m_fCullRadius)
            return CULLED_COMPLETE;
    }

    return CULLED_NONE;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::CullStatus
//
//  Returns true if the tree instance is outside of the frustum, false otherwise

inline bool CSpeedTreeCullEngine::CullStatus(const CSpeedTreeInstance* pTree) const
{
#ifdef SPEEDTREE_WORLD_TRANSLATE
    const float pPos[3] = 
    { 
        pTree->Pos( )[0] - m_afCameraPos[0], pTree->Pos( )[1] - m_afCameraPos[1], pTree->Pos( )[2] - m_afCameraPos[2]
    };
#else
    const float* pPos = pTree->Pos( );
#endif
    const float fUpAxisCenter = pTree->UpAxisCenter( );

    // test against the left, right, near, and far plane using the side radius
    const float fSideRadius = pTree->InstanceOf( )->SideCullRadius( ) * pTree->Scale( );
    for (int nPlane = NEAR_PLANE; nPlane <= LEFT_PLANE; ++nPlane)
    {
#ifdef SPEEDTREE_UPVECTOR_Y
        if (m_afFrustumPlanes[nPlane][0] * pPos[0] + 
            m_afFrustumPlanes[nPlane][1] * fUpAxisCenter + 
            m_afFrustumPlanes[nPlane][2] * pPos[2] + m_afFrustumPlanes[nPlane][3] < -fSideRadius)
            return true;
#else
        if (m_afFrustumPlanes[nPlane][0] * pPos[0] + 
            m_afFrustumPlanes[nPlane][1] * pPos[1] + 
            m_afFrustumPlanes[nPlane][2] * fUpAxisCenter + m_afFrustumPlanes[nPlane][3] < -fSideRadius)
            return true;
#endif
    }

    // test against the left, right, near, and far plane using the height radius
    const float fHeightRadius = pTree->InstanceOf( )->HeightCullRadius( ) * pTree->Scale( );
    for (int nPlane = BOTTOM_PLANE; nPlane <= TOP_PLANE; ++nPlane)
    {
#ifdef SPEEDTREE_UPVECTOR_Y
        if (m_afFrustumPlanes[nPlane][0] * pPos[0] + 
            m_afFrustumPlanes[nPlane][1] * fUpAxisCenter + 
            m_afFrustumPlanes[nPlane][2] * pPos[2] + m_afFrustumPlanes[nPlane][3] < -fHeightRadius)
            return true;
#else
        if (m_afFrustumPlanes[nPlane][0] * pPos[0] + 
            m_afFrustumPlanes[nPlane][1] * pPos[1] + 
            m_afFrustumPlanes[nPlane][2] * fUpAxisCenter + m_afFrustumPlanes[nPlane][3] < -fHeightRadius)
            return true;
#endif
    }

    return false;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::SetProjection

void CSpeedTreeCullEngine::SetProjection(float fAspectRatio, float fFieldOfView, float fFarClip)
{
    m_fAspectRatio = fAspectRatio;
    m_fFieldOfView = fFieldOfView; // degrees
    m_fFarPlane = fFarClip;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::SetCamera

void CSpeedTreeCullEngine::SetCamera(const float afCameraPos[3], const float afProjection[16], const float afModelviewMatrix[16])
{
    memcpy(m_afCameraPos, afCameraPos, 3 * sizeof(float));

    // "right" vector
    m_afCameraRight[0] = afModelviewMatrix[0];
    m_afCameraRight[1] = afModelviewMatrix[4];
    m_afCameraRight[2] = afModelviewMatrix[8];

    // "up" vector
    m_afCameraUp[0] = afModelviewMatrix[1];
    m_afCameraUp[1] = afModelviewMatrix[5];
    m_afCameraUp[2] = afModelviewMatrix[9];

    // "out of screen" vector
#ifdef SPEEDTREE_LEFT_HANDED_COORDS
    m_afCameraOut[0] = -afModelviewMatrix[2];
    m_afCameraOut[1] = -afModelviewMatrix[6];
    m_afCameraOut[2] = -afModelviewMatrix[10];
#else
    m_afCameraOut[0] = afModelviewMatrix[2];
    m_afCameraOut[1] = afModelviewMatrix[6];
    m_afCameraOut[2] = afModelviewMatrix[10];
#endif

    // compute new frustum box
    ComputeFrustum(afProjection, afModelviewMatrix);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::Cull

void CSpeedTreeCullEngine::Cull(void)
{
    st_assert(m_pCells);

    // set all regions to culled, modify later
    for (int i = 0; i < m_nNumCells; ++i)
        m_pCells[i].m_eCullStatus = CULLED_COMPLETE;
    m_vVisibleCells.resize(0);

    // convert from world-space frustum extents to grid cells holding those values
    const SCell* pMinCell = PosToCell(m_afFrustumMin);
    const SCell* pMaxCell = PosToCell(m_afFrustumMax);

    // run through axis-aligned viewport bounding box, cell by cell
    for (int nRow = pMinCell->m_nRow; nRow <= pMaxCell->m_nRow; ++nRow)
    {
        assert(nRow < m_nNumCellRows);
        for (int nCol = pMinCell->m_nCol; nCol <= pMaxCell->m_nCol; ++nCol)
        {
            assert(nCol < m_nNumCellCols);
            SCell* pCell = Cell(nRow, nCol);

            // for a given cell, check to see if it's culled, fully visible, or partially visible
            pCell->m_eCullStatus = CullStatus(pCell);

            // is the cell visible at all?
            if (pCell->m_eCullStatus != CULLED_COMPLETE)
            {
                // determine if the cell is all billboards, or a mixture of LOD types
                ComputeCellLod(pCell);
                
                // if all billboards, not much to do
                if (pCell->m_eLodStatus == LOD_MIX)
                {
                    // figure each tree's visibility
                    if (!pCell->m_vTrees.empty( ))
                    {
                        CSpeedTreeInstance** pTree = &(pCell->m_vTrees[0]);

                        int nNumTrees = int(pCell->m_vTrees.size( ));
                        for (int nTree = 0; nTree < nNumTrees; ++nTree)
                        {
                            (*pTree)->SetCulled(CullStatus(*pTree));
                            ++pTree;
                        }
                    }

                    // compute each tree's LOD value (since there's a mixture)
                    ComputeTreesLod(pCell);
                }

                m_vVisibleCells.push_back(pCell);
            }
        }
    }

    // billboards
    ProcessBillboards( );
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::First3dTree

CSpeedTreeInstance* CSpeedTreeCullEngine::First3dTree(int nBaseIndex)
{
    m_nCurrentBaseIndex = nBaseIndex;
    m_nCurrentCell = -1;

    NextCell( );

    return Next3dTree( );
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::Next3dTree
//
//  Designed to abstract the calling application from needing to know which
//  tree is in which cell, the tree's cull status, and it's LOD value.
//  Calling Next3dTree() in succession should yield a list of trees that
//  are visible and whose LOD value is greater than 0.0.
//
//  In order to maintain a well-performing order, the trees are returned
//  in sorted order (sorted by their base tree types since switching base
//  trees during rendering results in texture binds and other state changes).
//  Next3dTree() will continue to return values until the last tree is
//  reached that has the same base index as was passed into First3dTree().

CSpeedTreeInstance* CSpeedTreeCullEngine::Next3dTree(void)
{
    CSpeedTreeInstance* pNextTree = NULL;

    // how many visible cells are there?
    int nNumCells = int(m_vVisibleCells.size( ));

    // make sure we haven't exhausted available cells
    while (m_nCurrentCell < nNumCells)
    {
        // retrieve the current cell
        const SCell* pCell = m_vVisibleCells[m_nCurrentCell];

        // if this cell is all billboards, we should move to the next cell
        if (pCell->m_eLodStatus == LOD_ALL_BILLBOARDS)
        {
            NextCell( );
        }
        else
        {
            // how many trees are there total in this cell (visible or otherwise)?
            int nNumTrees = int(pCell->m_vTrees.size( ));

            // make sure the current index doesn't exceed the number of trees in the current cell
            while (m_nCurrentTree < nNumTrees)
            {
                // extract the next tree in the list
                CSpeedTreeInstance* pNextTree = pCell->m_vTrees[m_nCurrentTree];

                // make sure that we haven't moved over to the next set of base trees
                if (pNextTree->InstanceOf( )->SortIndex( ) == m_nCurrentBaseIndex)
                {
                    // advance to get the next tree on a subsequent Next3dTree call
                    ++m_nCurrentTree;

                    // there are some reasons we'd skip over the tree at this point:
                    //      > the tree has been culled
                    //      > the tree is at LOD level 0.0 (billboard)
                    if (!pNextTree->IsCulled( ) && !pNextTree->OnlyBillboardIsActive( ))
                        return pNextTree;
                }
                else
                {
                    // move to the next cell
                    break;
                }
            }

            NextCell( );
        }
    }

    return pNextTree;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::FirstBillboardCell

const CIdvInterleavedBuffer* CSpeedTreeCullEngine::FirstBillboardCell(SVisibleBB& sBBs)
{
    m_iCurrentBillboardCell = m_mBBs.begin( );

    return NextBillboardCell(sBBs);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::NextBillboardCell

const CIdvInterleavedBuffer* CSpeedTreeCullEngine::NextBillboardCell(SVisibleBB& sBBs)
{
    const CIdvInterleavedBuffer* pBuffer = NULL;

    if (m_iCurrentBillboardCell != m_mBBs.end( ))
    {
        pBuffer = m_iCurrentBillboardCell->first;
        sBBs.m_nNumVertBBs = m_iCurrentBillboardCell->second->m_nNumVertBBs;
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        sBBs.m_nNumHorzBBs = m_iCurrentBillboardCell->second->m_nNumHorzBBs;
#endif

        ++m_iCurrentBillboardCell;
    }

    return pBuffer;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::PosToCell

CSpeedTreeCullEngine::SCell* CSpeedTreeCullEngine::PosToCell(const float afPos[3]) const
{
    st_assert(afPos);
    st_assert(m_pCells);

#ifdef SPEEDTREE_UPVECTOR_Y
    float fWidthPercent = (afPos[0] - m_afForestExtents[0]) / (m_afForestExtents[3] - m_afForestExtents[0]);
    float fHeightPercent = (afPos[2] - m_afForestExtents[2]) / (m_afForestExtents[5] - m_afForestExtents[2]);
#else
    float fWidthPercent = (afPos[0] - m_afForestExtents[0]) / (m_afForestExtents[3] - m_afForestExtents[0]);
    float fHeightPercent = (afPos[1] - m_afForestExtents[1]) / (m_afForestExtents[4] - m_afForestExtents[1]);
#endif

    // clamp to [0.0, 1.0] range
    fWidthPercent = st_max(fWidthPercent, 0.0f);
    fHeightPercent = st_max(fHeightPercent, 0.0f);
    fWidthPercent = st_min(fWidthPercent, 1.0f);
    fHeightPercent = st_min(fHeightPercent, 1.0f);

    int nCol = fWidthPercent >= 1.0f ? m_nNumCellCols - 1 : int(fWidthPercent * m_nNumCellCols);
    st_assert(nCol >= 0 && nCol <= m_nNumCellCols);
    int nRow = fHeightPercent >= 1.0f ? m_nNumCellRows - 1 : int(fHeightPercent * m_nNumCellRows);
    st_assert(nRow >= 0 && nRow <= m_nNumCellRows);

    return Cell(nRow, nCol);
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::DeleteCells

void CSpeedTreeCullEngine::DeleteCells(void)
{
    if (m_nNumCells > -1)
    {
        st_delete_array<SCell>(m_pCells, "CSpeedTreeCullEngine::SCell[]");
        m_nNumCellRows = -1;
        m_nNumCellCols = -1;
        m_nNumCells = -1;
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::ComputeExtents
//
//  afExtents[0-2] = min x, min y, min z
//  afExtents[3-5] = max x, max y, max z

void CSpeedTreeCullEngine::ComputeExtents(const CSpeedTreeInstance* pTrees, int nNumTrees)
{
    if (pTrees && nNumTrees > 0)
    {
        for (int nTree = 0; nTree < nNumTrees; ++nTree)
        {
            const CSpeedTreeInstance* pTree = pTrees + nTree;
            
            // query tree's extents
            float afTreeExtents[6];
            pTree->InstanceOf( )->GetBoundingBox(afTreeExtents);

            for (int nAxis = 0; nAxis < 3; ++nAxis)
            {
                float fMinPoint = pTree->Pos( )[nAxis] + afTreeExtents[nAxis + 0];
                float fMaxPoint = pTree->Pos( )[nAxis] + afTreeExtents[nAxis + 3];

                m_afForestExtents[nAxis + 0] = st_min(m_afForestExtents[nAxis + 0], fMinPoint);
                m_afForestExtents[nAxis + 3] = st_max(m_afForestExtents[nAxis + 3], fMaxPoint);
            }
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::ComputeFrustum

void CSpeedTreeCullEngine::ComputeFrustum(const float afProjection[16], const float afModelview[16])
{
    const float* pModelView = afModelview;

#ifdef SPEEDTREE_WORLD_TRANSLATE
    // need to put the up translation back into the frustum to account for up/down view rotation
    idv::Transform cTransform;
    cTransform.Set(afModelview);
    #ifdef SPEEDTREE_UPVECTOR_Y
        cTransform.Translate(0.0f, -m_afCameraPos[1], 0.0f);
    #else
        cTransform.Translate(0.0f, 0.0f, -m_afCameraPos[2]);
    #endif
    pModelView = (float*)cTransform.m_afData;
#endif

    // setup useful vectors
    idv::Vec3 cCameraIn(-m_afCameraOut[0], -m_afCameraOut[1], -m_afCameraOut[2]);
    idv::Vec3 cCameraUp(m_afCameraUp[0], m_afCameraUp[1], m_afCameraUp[2]);
    idv::Vec3 cCameraRight(m_afCameraRight[0], m_afCameraRight[1], m_afCameraRight[2]);
    idv::Vec3 cCameraPos(m_afCameraPos[0], m_afCameraPos[1], m_afCameraPos[2]);
    idv::Vec3 cFarPoint = cCameraPos + cCameraIn * m_fFarPlane;

    // frustum points
    float fFrustumHeight = m_fFarPlane * tanf(idv::DegToRad(0.5f * m_fFieldOfView));
    float fFrustumWidth = fFrustumHeight * m_fAspectRatio;

    //idv::Vec3 acFrustum[5];
    m_acFrustumPoints[0] = cCameraPos;
    m_acFrustumPoints[1] = cFarPoint + cCameraRight * fFrustumWidth + cCameraUp * fFrustumHeight;
    m_acFrustumPoints[2] = cFarPoint - cCameraRight * fFrustumWidth + cCameraUp * fFrustumHeight;
    m_acFrustumPoints[3] = cFarPoint - cCameraRight * fFrustumWidth - cCameraUp * fFrustumHeight;
    m_acFrustumPoints[4] = cFarPoint + cCameraRight * fFrustumWidth - cCameraUp * fFrustumHeight;

    // find min/max (x,y) coordinates
    m_afFrustumMin[0] = m_afFrustumMin[1] = m_afFrustumMin[2] = FLT_MAX;
    m_afFrustumMax[0] = m_afFrustumMax[1] = m_afFrustumMax[2] =-FLT_MAX;
    for (int i = 0; i < 5; ++i)
    {
        m_afFrustumMin[0] = st_min(m_afFrustumMin[0], m_acFrustumPoints[i][0]);
        m_afFrustumMax[0] = st_max(m_afFrustumMax[0], m_acFrustumPoints[i][0]);
#ifdef SPEEDTREE_UPVECTOR_Y
        m_afFrustumMin[2] = st_min(m_afFrustumMin[2], m_acFrustumPoints[i][2]);
        m_afFrustumMax[2] = st_max(m_afFrustumMax[2], m_acFrustumPoints[i][2]);
#else
        m_afFrustumMin[1] = st_min(m_afFrustumMin[1], m_acFrustumPoints[i][1]);
        m_afFrustumMax[1] = st_max(m_afFrustumMax[1], m_acFrustumPoints[i][1]);
#endif
    }

    // grow the frustum points out by the largest possible tree extents
#ifdef SPEEDTREE_UPVECTOR_Y
    m_afFrustumMin[0] -= m_fLongestTreeExtent;
    m_afFrustumMin[2] -= m_fLongestTreeExtent;
    m_afFrustumMax[0] += m_fLongestTreeExtent;
    m_afFrustumMax[2] += m_fLongestTreeExtent;
#else
    m_afFrustumMin[0] -= m_fLongestTreeExtent;
    m_afFrustumMin[1] -= m_fLongestTreeExtent;
    m_afFrustumMax[0] += m_fLongestTreeExtent;
    m_afFrustumMax[1] += m_fLongestTreeExtent;
#endif

    // combine the two matrices (multiply projection by modelview)
    float afClip[16] =
    {
        afModelview[0] * afProjection[0] + pModelView[1] * afProjection[4] + pModelView[2] * afProjection[8] + pModelView[3] * afProjection[12],
        afModelview[0] * afProjection[1] + pModelView[1] * afProjection[5] + pModelView[2] * afProjection[9] + pModelView[3] * afProjection[13],
        afModelview[0] * afProjection[2] + pModelView[1] * afProjection[6] + pModelView[2] * afProjection[10] + pModelView[3] * afProjection[14],
        afModelview[0] * afProjection[3] + pModelView[1] * afProjection[7] + pModelView[2] * afProjection[11] + pModelView[3] * afProjection[15],

        afModelview[4] * afProjection[0] + pModelView[5] * afProjection[4] + pModelView[6] * afProjection[8] + pModelView[7] * afProjection[12],
        afModelview[4] * afProjection[1] + pModelView[5] * afProjection[5] + pModelView[6] * afProjection[9] + pModelView[7] * afProjection[13],
        afModelview[4] * afProjection[2] + pModelView[5] * afProjection[6] + pModelView[6] * afProjection[10] + pModelView[7] * afProjection[14],
        afModelview[4] * afProjection[3] + pModelView[5] * afProjection[7] + pModelView[6] * afProjection[11] + pModelView[7] * afProjection[15],

        afModelview[8] * afProjection[0] + pModelView[9] * afProjection[4] + pModelView[10] * afProjection[8] + pModelView[11] * afProjection[12],
        afModelview[8] * afProjection[1] + pModelView[9] * afProjection[5] + pModelView[10] * afProjection[9] + pModelView[11] * afProjection[13],
        afModelview[8] * afProjection[2] + pModelView[9] * afProjection[6] + pModelView[10] * afProjection[10] + pModelView[11] * afProjection[14],
        afModelview[8] * afProjection[3] + pModelView[9] * afProjection[7] + pModelView[10] * afProjection[11] + pModelView[11] * afProjection[15],

        afModelview[12] * afProjection[0] + pModelView[13] * afProjection[4] + pModelView[14] * afProjection[8] + pModelView[15] * afProjection[12],
        afModelview[12] * afProjection[1] + pModelView[13] * afProjection[5] + pModelView[14] * afProjection[9] + pModelView[15] * afProjection[13],
        afModelview[12] * afProjection[2] + pModelView[13] * afProjection[6] + pModelView[14] * afProjection[10] + pModelView[15] * afProjection[14],
        afModelview[12] * afProjection[3] + pModelView[13] * afProjection[7] + pModelView[14] * afProjection[11] + pModelView[15] * afProjection[15]
    };

    // extract the numbers for the RIGHT plane
    m_afFrustumPlanes[RIGHT_PLANE][0] = afClip[3] - afClip[0];
    m_afFrustumPlanes[RIGHT_PLANE][1] = afClip[7] - afClip[4];
    m_afFrustumPlanes[RIGHT_PLANE][2] = afClip[11] - afClip[8];
    m_afFrustumPlanes[RIGHT_PLANE][3] = afClip[15] - afClip[12];

    // normalize the result
    float t = sqrt( m_afFrustumPlanes[RIGHT_PLANE][0] * m_afFrustumPlanes[RIGHT_PLANE][0] + m_afFrustumPlanes[RIGHT_PLANE][1] * m_afFrustumPlanes[RIGHT_PLANE][1] + m_afFrustumPlanes[RIGHT_PLANE][2] * m_afFrustumPlanes[RIGHT_PLANE][2] );
    m_afFrustumPlanes[RIGHT_PLANE][0] /= t;
    m_afFrustumPlanes[RIGHT_PLANE][1] /= t;
    m_afFrustumPlanes[RIGHT_PLANE][2] /= t;
    m_afFrustumPlanes[RIGHT_PLANE][3] /= t;

    // extract the numbers for the LEFT plane
    m_afFrustumPlanes[LEFT_PLANE][0] = afClip[3] + afClip[0];
    m_afFrustumPlanes[LEFT_PLANE][1] = afClip[7] + afClip[4];
    m_afFrustumPlanes[LEFT_PLANE][2] = afClip[11] + afClip[8];
    m_afFrustumPlanes[LEFT_PLANE][3] = afClip[15] + afClip[12];

    // normalize the result
    t = sqrt( m_afFrustumPlanes[LEFT_PLANE][0] * m_afFrustumPlanes[LEFT_PLANE][0] + m_afFrustumPlanes[LEFT_PLANE][1] * m_afFrustumPlanes[LEFT_PLANE][1] + m_afFrustumPlanes[LEFT_PLANE][2] * m_afFrustumPlanes[LEFT_PLANE][2] );
    m_afFrustumPlanes[LEFT_PLANE][0] /= t;
    m_afFrustumPlanes[LEFT_PLANE][1] /= t;
    m_afFrustumPlanes[LEFT_PLANE][2] /= t;
    m_afFrustumPlanes[LEFT_PLANE][3] /= t;

    // extract the BOTTOM plane
    m_afFrustumPlanes[BOTTOM_PLANE][0] = afClip[3] + afClip[1];
    m_afFrustumPlanes[BOTTOM_PLANE][1] = afClip[7] + afClip[5];
    m_afFrustumPlanes[BOTTOM_PLANE][2] = afClip[11] + afClip[9];
    m_afFrustumPlanes[BOTTOM_PLANE][3] = afClip[15] + afClip[13];

    // normalize the result
    t = sqrt( m_afFrustumPlanes[BOTTOM_PLANE][0] * m_afFrustumPlanes[BOTTOM_PLANE][0] + m_afFrustumPlanes[BOTTOM_PLANE][1] * m_afFrustumPlanes[BOTTOM_PLANE][1] + m_afFrustumPlanes[BOTTOM_PLANE][2] * m_afFrustumPlanes[BOTTOM_PLANE][2] );
    m_afFrustumPlanes[BOTTOM_PLANE][0] /= t;
    m_afFrustumPlanes[BOTTOM_PLANE][1] /= t;
    m_afFrustumPlanes[BOTTOM_PLANE][2] /= t;
    m_afFrustumPlanes[BOTTOM_PLANE][3] /= t;

    // extract the TOP plane
    m_afFrustumPlanes[TOP_PLANE][0] = afClip[3] - afClip[1];
    m_afFrustumPlanes[TOP_PLANE][1] = afClip[7] - afClip[5];
    m_afFrustumPlanes[TOP_PLANE][2] = afClip[11] - afClip[9];
    m_afFrustumPlanes[TOP_PLANE][3] = afClip[15] - afClip[13];

    // Normalize the result
    t = sqrt( m_afFrustumPlanes[TOP_PLANE][0] * m_afFrustumPlanes[TOP_PLANE][0] + m_afFrustumPlanes[TOP_PLANE][1] * m_afFrustumPlanes[TOP_PLANE][1] + m_afFrustumPlanes[TOP_PLANE][2] * m_afFrustumPlanes[TOP_PLANE][2] );
    m_afFrustumPlanes[TOP_PLANE][0] /= t;
    m_afFrustumPlanes[TOP_PLANE][1] /= t;
    m_afFrustumPlanes[TOP_PLANE][2] /= t;
    m_afFrustumPlanes[TOP_PLANE][3] /= t;

    // extract the FAR plane
    m_afFrustumPlanes[FAR_PLANE][0] = afClip[3] - afClip[2];
    m_afFrustumPlanes[FAR_PLANE][1] = afClip[7] - afClip[6];
    m_afFrustumPlanes[FAR_PLANE][2] = afClip[11] - afClip[10];
    m_afFrustumPlanes[FAR_PLANE][3] = afClip[15] - afClip[14];

    // normalize the result
    t = sqrt( m_afFrustumPlanes[FAR_PLANE][0] * m_afFrustumPlanes[FAR_PLANE][0] + m_afFrustumPlanes[FAR_PLANE][1] * m_afFrustumPlanes[FAR_PLANE][1] + m_afFrustumPlanes[FAR_PLANE][2] * m_afFrustumPlanes[FAR_PLANE][2] );
    m_afFrustumPlanes[FAR_PLANE][0] /= t;
    m_afFrustumPlanes[FAR_PLANE][1] /= t;
    m_afFrustumPlanes[FAR_PLANE][2] /= t;
    m_afFrustumPlanes[FAR_PLANE][3] /= t;

    // extract the NEAR plane
    m_afFrustumPlanes[NEAR_PLANE][0] = afClip[3] + afClip[2];
    m_afFrustumPlanes[NEAR_PLANE][1] = afClip[7] + afClip[6];
    m_afFrustumPlanes[NEAR_PLANE][2] = afClip[11] + afClip[10];
    m_afFrustumPlanes[NEAR_PLANE][3] = afClip[15] + afClip[14];

    // normalize the result
    t = sqrt( m_afFrustumPlanes[NEAR_PLANE][0] * m_afFrustumPlanes[NEAR_PLANE][0] + m_afFrustumPlanes[NEAR_PLANE][1] * m_afFrustumPlanes[NEAR_PLANE][1] + m_afFrustumPlanes[NEAR_PLANE][2] * m_afFrustumPlanes[NEAR_PLANE][2] );
    m_afFrustumPlanes[NEAR_PLANE][0] /= t;
    m_afFrustumPlanes[NEAR_PLANE][1] /= t;
    m_afFrustumPlanes[NEAR_PLANE][2] /= t;
    m_afFrustumPlanes[NEAR_PLANE][3] /= t;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::ComputeCellLod

void CSpeedTreeCullEngine::ComputeCellLod(SCell* pCell) const
{
    assert(pCell);

    // determine if region should be all billboards
    float fDistance = idv::Vec3(pCell->m_afCenter).Distance(idv::Vec3(m_afCameraPos));
    fDistance -= pCell->m_fCullRadius;

    // if far enough away, it's all billboards and no individual tree check is necessary
    if (fDistance >= m_fFarLod)
        pCell->m_eLodStatus = LOD_ALL_BILLBOARDS;
    else
        pCell->m_eLodStatus = LOD_MIX;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::ComputeTreesLod

void CSpeedTreeCullEngine::ComputeTreesLod(SCell* pCell) const
{
    assert(pCell);
    assert(pCell->m_eCullStatus != CULLED_COMPLETE);

    if (pCell->m_eLodStatus == LOD_MIX)
    {
        int nNumTrees = int(pCell->m_vTrees.size( ));
        if (pCell->m_eCullStatus == CULLED_NONE)
        {
            for (int nTree = 0; nTree < nNumTrees; ++nTree)
            {
                CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];

                // compute tree LOD
                float fDistance = idv::Vec3(pTree->Pos( )).Distance(idv::Vec3(m_afCameraPos));

                // SpeedTreeRT assumes 1.0 = highest, 0.0 = lowest
                float fLod = 1.0f - (fDistance - m_fNearLod) / (m_fFarLod - m_fNearLod);
                fLod = st_max(fLod, 0.0f);
                fLod = st_min(fLod, 1.0f);
                pTree->UpdateLod(fLod);
            }
        }
        else // PARTIALLY_VISIBLE
        {
            for (int nTree = 0; nTree < nNumTrees; ++nTree)
            {
                CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];
                if (!pTree->IsCulled( ))
                {
                    // compute tree LOD
                    float fDistance = idv::Vec3(pTree->Pos( )).Distance(idv::Vec3(m_afCameraPos));

                    // SpeedTreeRT assumes 1.0 = highest, 0.0 = lowest
                    float fLod = 1.0f - (fDistance - m_fNearLod) / (m_fFarLod - m_fNearLod);
                    fLod = st_max(fLod, 0.0f);
                    fLod = st_min(fLod, 1.0f);
                    pTree->UpdateLod(fLod);
                }
            }
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::NextCell

void CSpeedTreeCullEngine::NextCell(void)
{
    // advance to the next cell     
    ++m_nCurrentCell;

    int nNumCells = int(m_vVisibleCells.size( ));
    while (m_nCurrentCell < nNumCells)
    {
        // set tree index to first tree of index m_nCurrentBaseIndex
        st_assert(m_nCurrentBaseIndex < int(m_vVisibleCells[m_nCurrentCell]->m_vBaseIndices.size( )));
        m_nCurrentTree = m_vVisibleCells[m_nCurrentCell]->m_vBaseIndices[m_nCurrentBaseIndex];

        // are there no trees of this base type to render?
        if (m_nCurrentTree == -1 || m_vVisibleCells[m_nCurrentCell]->m_eLodStatus != LOD_MIX)
        {
            // if not, advance the cell index and try again
            ++m_nCurrentCell;
        }
        else
            break;
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::ProcessBillboards

void CSpeedTreeCullEngine::ProcessBillboards(void)
{
    // of the cells currently in the billboard map, find out which are no longer visible
    for (st_map_cells::iterator iMap = m_mBBs.begin( ); iMap != m_mBBs.end( ); )
    {
        // get easier-to-use handles on map contents
        CIdvInterleavedBuffer* pBillboardVB = iMap->first;
        SCell* pCell = iMap->second;

        // if a region is culled out or isn't composed entirely of billboards, it
        // should be removed from this map and its render buffer made available
        if (pCell &&
            pCell->m_eCullStatus == CULLED_COMPLETE)
        {
            // this cell is being removed, so its billboard VB is no longer valid
            pCell->m_pBillboardVB = NULL;

            // make this VB available for use with another cell
            if (pBillboardVB)
                m_lBufferList.push_front(pBillboardVB);

            m_mBBs.erase(iMap++);
        }
        else
            ++iMap;
    }

    // run through the visible cells
    int nNumCells = int(m_vVisibleCells.size( ));
    for (int nCell = 0; nCell < nNumCells; ++nCell)
    {
        SCell* pCell = m_vVisibleCells[nCell];

        if (!pCell->m_vTrees.empty( ))
        {
            // if a cell is a mixture, then it's billboards are almost always in need of
            // updating (since they're not LOD_ALL_BILLBOARDS)
            if (pCell->m_eLodStatus == LOD_MIX)
            {
                // if a render buffer is already assigned, use it, otherwise get a new one
                CIdvInterleavedBuffer* pVB = pCell->m_pBillboardVB;
                if (!pVB)
                    pVB = NextRenderBuffer( );

                // fill the vb with bb data
                PopulateVertexBuffer_PartialBBs(pVB, pCell);

                // assign the active VB to the cell
                pCell->m_pBillboardVB = pVB;

                // store the association in the map
                m_mBBs[pVB] = pCell;

            }

            // looking for cells that i) has only billboards, ii) has at least one tree, and
            // iii) does not yet have a render buffer assigned to it - these are likely to be
            // regions that have just come into the back (or distant side) of the frustum.
            else if (pCell->m_eLodStatus == LOD_ALL_BILLBOARDS &&
                     (!pCell->m_pBillboardVB || pCell->m_nNumVertBBs != int(pCell->m_vTrees.size( ))))
            {
                // is a render buffer available off the stack or should a new one be made?
                CIdvInterleavedBuffer* pVB = pCell->m_pBillboardVB;
                if (!pVB)
                    pVB = NextRenderBuffer( );

                // fill the vb with bb data
                PopulateVertexBuffer_AllBBs(pVB, pCell);

                // assign the active VB to the cell
                if (!pCell->m_pBillboardVB)
                    pCell->m_pBillboardVB = pVB;

                // store the association in the map
                m_mBBs[pVB] = pCell;
            }
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::PopulateVertexBuffer_AllBBs

void CSpeedTreeCullEngine::PopulateVertexBuffer_AllBBs(CIdvInterleavedBuffer* pVB, SCell* pCell)
{
    st_assert(m_pStagingBuffer);

    // copy destination
    unsigned char* pDest = m_pStagingBuffer;

    // copy the mix of trees into buffer - the order is unimportant
    pCell->m_nNumVertBBs = int(pCell->m_vTrees.size( ));
    if (pCell->m_nNumVertBBs > 0)
    {
        // fill in normal billboards
        for (int nTree = 0; nTree < pCell->m_nNumVertBBs; ++nTree)
        {
            // get handles on the current instance and the base it represents
            const CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];
            CSpeedTreeWrapper* pBase = pTree->InstanceOf( );

            pBase->GetVertBillboardBuffer( ).UpdateVertical(pTree->Pos( ), pTree->Rotation( ), 1.0f, pTree->Scale( ));
            memcpy(pDest, &pBase->GetVertBillboardBuffer( ), SSpeedTreeBillboard::Size( ));
            pDest += SSpeedTreeBillboard::Size( );
        }

#ifdef SPEEDTREE_HORZ_BILLBOARDS
        // fill in horizontal billboards
        pCell->m_nNumHorzBBs = 0;
        for (int nTree = 0; nTree < pCell->m_nNumVertBBs; ++nTree)
        {
            // get handles on the current instance and the base it represents
            const CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];
            CSpeedTreeWrapper* pBase = pTree->InstanceOf( );
            if (pBase->HasHorzBillboard( ))
            {
                const CSpeedTreeWrapper::SGeometry::SHorzBillboard& sHorzBB = pBase->GetHorzBillboard( );

                pBase->GetHorzBillboardBuffer( ).UpdateHorizontal(sHorzBB, pTree->Pos( ), pTree->Rotation( ), 1.0f, pTree->Scale( ));
                memcpy(pDest, &pBase->GetHorzBillboardBuffer( ), SSpeedTreeBillboard::Size( ));
                pDest += SSpeedTreeBillboard::Size( );
                ++pCell->m_nNumHorzBBs;
            }
        }
        pVB->SetBuffer(m_pStagingBuffer, 2 * pCell->m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#else
        pVB->SetBuffer(m_pStagingBuffer, pCell->m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#endif
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::PopulateVertexBuffer_PartialBBs

void CSpeedTreeCullEngine::PopulateVertexBuffer_PartialBBs(CIdvInterleavedBuffer* pVB, SCell* pCell)
{
    // copy destination
    unsigned char* pDest = m_pStagingBuffer;

    // copy the mix of trees into buffer - the order is unimportant
    int nNumTrees = int(pCell->m_vTrees.size( ));
    if (nNumTrees > 0)
    {
        // fill in normal billboards
        pCell->m_nNumVertBBs = 0;
        for (int nTree = 0; nTree < nNumTrees; ++nTree)
        {
            // get handles on the current instance and the base it represents
            CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];
            if (pTree->BillboardIsActive( ))
            {
#ifdef SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS
                pTree->SetCulled(CullStatus(pTree));
                if (!pTree->IsCulled( ))
                {
#endif
                    CSpeedTreeWrapper* pBase = pTree->InstanceOf( );

                    pBase->GetVertBillboardBuffer( ).UpdateVertical(pTree->Pos( ), pTree->Rotation( ), pTree->GetBillboardFade( ), pTree->Scale( ));
                    memcpy(pDest, &pBase->GetVertBillboardBuffer( ), SSpeedTreeBillboard::Size( ));
                    pDest += SSpeedTreeBillboard::Size( );
                    ++pCell->m_nNumVertBBs;
#ifdef SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS
                }
#endif
            }
        }

#ifdef SPEEDTREE_HORZ_BILLBOARDS
        // fill in horizontal billboards
        pCell->m_nNumHorzBBs = 0;
        for (int nTree = 0; nTree < nNumTrees; ++nTree)
        {
            // get handles on the current instance and the base it represents
            const CSpeedTreeInstance* pTree = pCell->m_vTrees[nTree];
            if (pTree->BillboardIsActive( ))
            {
#ifdef SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS
                // pTree->SetCulled() was called by the vertical processing loop above
                if (!pTree->IsCulled( ))
                {
#endif
                    CSpeedTreeWrapper* pBase = pTree->InstanceOf( );
                    if (pBase->HasHorzBillboard( ))
                    {
                        const CSpeedTreeWrapper::SGeometry::SHorzBillboard& sHorzBB = pBase->GetHorzBillboard( );

                        pBase->GetHorzBillboardBuffer( ).UpdateHorizontal(sHorzBB, pTree->Pos( ), pTree->Rotation( ), pTree->GetBillboardFade( ), pTree->Scale( ));
                        memcpy(pDest, &pBase->GetHorzBillboardBuffer( ), SSpeedTreeBillboard::Size( ));
                        pDest += SSpeedTreeBillboard::Size( );
                        ++pCell->m_nNumHorzBBs;
                    }
#ifdef SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS
                }
#endif
            }
        }
        pVB->SetBuffer(m_pStagingBuffer, 2 * pCell->m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));

#else
        pVB->SetBuffer(m_pStagingBuffer, pCell->m_nNumVertBBs * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#endif
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::NextRenderBuffer

CIdvInterleavedBuffer* CSpeedTreeCullEngine::NextRenderBuffer(void)
{
    CIdvInterleavedBuffer* pRenderBuffer = NULL;

    if (m_lBufferList.empty( ))
    {
        // stack is empty, so make a new one
        pRenderBuffer = new ("CSpeedTreeCullEngine::CIdvInterleavedBuffer") CIdvInterleavedBuffer;
        pRenderBuffer->SetStride(sizeof(SSpeedTreeBillboard::SVertex));
        pRenderBuffer->SetVertexOffset(4, 0);
        pRenderBuffer->SetTexCoordOffset(0, 4, 4 * sizeof(float));
        pRenderBuffer->SetTexCoordOffset(1, 4, (4 + 4) * sizeof(float));
        pRenderBuffer->SetTexCoordOffset(2, 3, (4 + 4 + 4) * sizeof(float));
#ifdef SPEEDTREE_HORZ_BILLBOARDS
        pRenderBuffer->SetMaxNumVertices(2 * m_nMaxTreesInOneCell * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#else
        pRenderBuffer->SetMaxNumVertices(m_nMaxTreesInOneCell * SSpeedTreeBillboard::NumVerticesPerBillboard( ));
#endif
    }
    else
    {
        // stack has at least one, so use the first available
        pRenderBuffer = m_lBufferList.front( );
        m_lBufferList.pop_front( );
    }
    st_assert(pRenderBuffer);

    return pRenderBuffer;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::GetFrustumCenter

void CSpeedTreeCullEngine::GetFrustumCenter(float afCenter[3])
{
#ifdef SPEEDTREE_UPVECTOR_Y
    afCenter[0] = -0.5f * (m_afFrustumMax[0] + m_afFrustumMin[0]);
    afCenter[1] = 0.5f * (m_afFrustumMax[2] + m_afFrustumMin[2]);
#else
    afCenter[0] = 0.5f * (m_afFrustumMax[0] + m_afFrustumMin[0]);
    afCenter[1] = 0.5f * (m_afFrustumMax[1] + m_afFrustumMin[1]);
#endif
    afCenter[2] = 0.0f;
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeCullEngine::GetFrustumExtents

void CSpeedTreeCullEngine::GetFrustumExtents(float afMin[3], float afMax[3])
{
    memcpy(afMin, m_afFrustumMin, 3 * sizeof(float));
    memcpy(afMax, m_afFrustumMax, 3 * sizeof(float));
}



