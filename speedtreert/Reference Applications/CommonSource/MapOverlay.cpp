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

#include "MapOverlay.h"


#ifdef SPEEDTREE_EXTRAS

#include "UpVector.h"
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Constants

const int c_nMaxOverlayBufferVerts = 200000;


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::CMapOverlay

CMapOverlay::CMapOverlay( )
{
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::Init

bool CMapOverlay::Init(const st_string& strResourcePath)
{
    bool bSuccess = false;

    // full shader pathname
#ifdef PS3
    st_string strShaderFile = strResourcePath + "SpeedTreeShaders.cgelf";
#else
    st_string strShaderFile = strResourcePath + "Overlay.fx";
#endif

    // load shader and compile and runtime
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    st_vector_string vNoDefines;
    st_string strShaderError = m_cEffect.Load(strShaderFile, vNoDefines);
    if (strShaderError.empty( ))
    {
        // find technique
        m_cTechnique = m_cEffect.GetTechnique("Overlay");
        st_assert(m_cTechnique.IsValid( ));

        // find constants
        (void) m_cEffect.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cEffect.GetConstant(m_conColor, "g_vOverlayColor");

#ifdef SPEEDTREE_OPENGL
        if (!m_cTechnique.QueryPrograms("OverlayVS", "OverlayPS"))
            IdvError("Failed to find map overlay CG programs\n");
#endif

        bSuccess = m_cTechnique.IsValid( ) &&
                   m_conWorldViewProjectionMatrix.IsValid( ) &&
                   m_conColor.IsValid( );
    }
    else
        IdvError("Failed to load FX file [%s]: %s\n", strShaderFile.c_str( ), strShaderError.c_str( ));
#else
    st_string strShaderError = m_cTechnique.LoadBinary(strShaderFile, "OverlayVS", "OverlayPS");
    if (strShaderError.empty( ))
    {
        (void) m_cTechnique.GetConstant(m_conWorldViewProjectionMatrix, "g_mModelViewProj");
        (void) m_cTechnique.GetConstant(m_conColor, "g_vOverlayColor", CIdvTechnique::PIXEL_SHADER);

        bSuccess = true;
    }
    else
        IdvError("Failed to load Overlay.vpo/fpo: %s\n", strShaderError.c_str( ));
#endif

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::Draw

void CMapOverlay::Draw(const st_vector_forestp& vForests,
                       unsigned long ulRenderBitVector,
                       const float afExtents[6],
                       float fZoomFactor,
                       unsigned int uiScreenWidth,
                       unsigned int uiScreenHeight)
{
    if (vForests.empty( ))
        return;
    int nNumForests = int(vForests.size( ));
    CSpeedTreeForest* pFirstForest = vForests[0];

    SetupProjection(afExtents, vForests[0], fZoomFactor, uiScreenWidth, uiScreenHeight);

    // set rendering state
    {
        const float c_fPointSize = 2.0f;

#ifdef SPEEDTREE_OPENGL
#ifndef PS3
        glPushAttrib(GL_ENABLE_BIT | GL_POINT_BIT);
#endif // PS3
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glPointSize(c_fPointSize);
        glDisable(GL_TEXTURE_2D);
#endif // SPEEDTREE_OPENGL

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ALPHATESTENABLE, false);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ALPHABLENDENABLE, true);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ZENABLE, false);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_POINTSIZE, *((DWORD*) &c_fPointSize));
#endif // SPEEDTREE_DIRECTX9 | _XBOX

        // initialize vertex buffers if needed
        if (m_cVertexBuffer.NumVertices( ) == 0)
        {
            m_cVertexBuffer.SetStride(sizeof(idv::Vec3));
            m_cVertexBuffer.SetVertexOffset(3, 0);
            m_cVertexBuffer.SetMaxNumVertices(c_nMaxOverlayBufferVerts);
        }

        (void) m_cTechnique.Begin( );
    }

    // render a single background
    DrawBackground(afExtents);

    // draw multiple grids
    for (int nForest = 0; nForest < nNumForests; ++nForest)
        DrawGrid(vForests[nForest], afExtents, 0.3f / nNumForests);

    DrawFrustum(pFirstForest->m_cCullEngine.m_acFrustumPoints,
                pFirstForest->m_cCullEngine.m_afFrustumMin,
                pFirstForest->m_cCullEngine.m_afFrustumMax);

    for (int nForest = 0; nForest < nNumForests; ++nForest)
        DrawActiveCells(vForests[nForest], afExtents, 1.0f / nNumForests);

    if (ulRenderBitVector & CSpeedTreeForest::BILLBOARDS)
        for (int nForest = 0; nForest < nNumForests; ++nForest)
            DrawBillboardTrees(vForests[nForest]);

    if ((ulRenderBitVector & CSpeedTreeForest::LEAVES) ||
        (ulRenderBitVector & CSpeedTreeForest::BRANCHES) ||
        (ulRenderBitVector & CSpeedTreeForest::FRONDS))
    {
        int nForest = 0;
        for (nForest = 0; nForest < nNumForests; ++nForest)
            DrawMeshTrees(vForests[nForest]);

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
        for (nForest = 0; nForest < nNumForests; ++nForest)
            DrawLocalWindTrees(vForests[nForest]);
#endif
    }

#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
    st_vector_windsource vWindSources;
    pFirstForest->GetLocalWindSources(vWindSources);
    DrawLocalWindSources(vWindSources);
#endif

    // restore rendering state
    {
        (void) m_cTechnique.End( );

#ifdef SPEEDTREE_OPENGL
#ifndef PS3
        glPopAttrib( );
#else
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glEnable(GL_ALPHA_TEST);
        glPointSize(1.0f);
#endif // PS3
#endif // SPEEDTREE_OPENGL

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ALPHATESTENABLE, true);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ALPHABLENDENABLE, false);
        CIdvEffect::GetDevice( )->SetRenderState(D3DRS_ZENABLE, true);
#endif
    }
}


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeForest::AdjustForAspectRatio

static void AdjustForAspectRatio(int nWindowWidth, int nWindowHeight, float afMin[2], float afMax[2], float afNewMin[2], float afNewMax[2])
{
    float fAspect = (float) nWindowHeight / (float) nWindowWidth;
    afNewMin[0] = afMin[0];
    afNewMin[1] = afMin[1];
    afNewMax[0] = afMax[0];
    afNewMax[1] = afMax[1];

    float fXDistance = (afMax[0] - afMin[0]);
    float fYDistance = (afMax[1] - afMin[1]);
    float fWidth = fXDistance;
    float fHeight = fYDistance;
    if (fYDistance > fXDistance)// && false)
    {
        float fTemp = fHeight / fAspect;
        float fAdjust = (fTemp - fWidth) / 2.0f;
        afNewMin[0] -= fAdjust;
        afNewMax[0] += fAdjust;
        fWidth = afNewMax[0] - afNewMin[0];
        if (fWidth < fXDistance)
        {
            fAdjust = (fXDistance - fWidth) / 2.0f;
            afNewMin[0] -= fAdjust;
            afNewMax[0] += fAdjust;
            fWidth = afNewMax[0] - afNewMin[0];
            fTemp = fWidth * fAspect;
            fAdjust = (fTemp - fHeight) / 2.0f;
            afNewMax[1] += fAdjust;
            afNewMin[1] -= fAdjust;
        }
    }
    else
    {
        float fTemp = fWidth * fAspect;
        float fAdjust = (fTemp - fHeight) / 2.0f;
        afNewMax[1] += fAdjust;
        afNewMin[1] -= fAdjust;
        fHeight = afNewMax[1] - afNewMin[1];
        if (fHeight < fYDistance)
        {
            fAdjust = (fYDistance - fHeight) / 2.0f;
            afNewMax[1] += fAdjust;
            afNewMin[1] -= fAdjust;
            fHeight = afNewMax[1] - afNewMin[1];
            fTemp = fHeight / fAspect;
            fAdjust = (fTemp - fWidth) / 2.0f;
            afNewMin[0] -= fAdjust;
            afNewMax[0] += fAdjust;
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::SetupProjection

void CMapOverlay::SetupProjection(const float afExtents[6],
                                  CSpeedTreeForest* pFrustumForest,
                                  float fZoomFactor,
                                  unsigned int uiScreenWidth,
                                  unsigned int uiScreenHeight)
{
    // overlay extents should be the forest's extents merged with the frustum's extents
    idv::Region cExtents;

    // merge with forest's extents
    cExtents = cExtents ^ idv::Vec3(afExtents);
    cExtents = cExtents ^ idv::Vec3(afExtents + 3);

    // merge with frustum's extents
    idv::Vec3 cFrustumMin, cFrustumMax;
    pFrustumForest->m_cCullEngine.GetFrustumExtents(cFrustumMin, cFrustumMax);
    cExtents = cExtents ^ cFrustumMin;
    cExtents = cExtents ^ cFrustumMax;

    // use the center of the frustum, not the camera position
    float afCenter[3];
    pFrustumForest->m_cCullEngine.GetFrustumCenter(afCenter);

    // adjust the center to work with the ortho projection below
    afCenter[0] -= cExtents.MidValue(0);
    afCenter[1] -= cExtents.MidValue(1);
    afCenter[2] -= cExtents.MidValue(2);

    // compute view extents based on keeping the frustum centered
#ifdef SPEEDTREE_UPVECTOR_Y
    float afCurrentMin[2] = { cExtents.m_cMin[0] + afCenter[0], cExtents.m_cMin[2] + afCenter[2] };
    float afCurrentMax[2] = { cExtents.m_cMax[0] + afCenter[0], cExtents.m_cMax[2] + afCenter[2] };
#else
    float afCurrentMin[2] = { cExtents.m_cMin[0] + afCenter[0], cExtents.m_cMin[1] + afCenter[1] };
    float afCurrentMax[2] = { cExtents.m_cMax[0] + afCenter[0], cExtents.m_cMax[1] + afCenter[1] };
#endif

    // adjust for screen aspect ratio
    float afNewMin[2], afNewMax[2];
    AdjustForAspectRatio(uiScreenWidth, uiScreenHeight, afCurrentMin, afCurrentMax, afNewMin, afNewMax);

    idv::Transform matOrthoProjection;
    idv::Transform matModelview;
    matModelview.Translate(afCenter[0], afCenter[1], 0.0f);
    matModelview.Scale(fZoomFactor, fZoomFactor, 1.0f);
    matModelview.Translate(-afCenter[0], -afCenter[1], 0.0f);
#ifdef SPEEDTREE_OPENGL
    glMatrixMode(GL_PROJECTION);
    glPushMatrix( );
    glLoadIdentity( );
#ifdef PS3
    glOrthof(afNewMin[0], afNewMax[0], afNewMin[1], afNewMax[1], -200000.0f, 200000.0f);
#else
    glOrtho(afNewMin[0], afNewMax[0], afNewMin[1], afNewMax[1], -200000.0f, 200000.0f);
#endif
    glGetFloatv(GL_PROJECTION_MATRIX, matOrthoProjection);
    glPopMatrix( );
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity( );
#endif
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    D3DXMatrixOrthoOffCenterLH((D3DXMATRIX*) &matOrthoProjection, afNewMin[0], afNewMax[0], afNewMin[1], afNewMax[1], -200000.0f, 200000.0f);
#endif

    CIdvConstant::UpdateModelviewProjectionMatrix(matOrthoProjection, matModelview);
    (void) m_conWorldViewProjectionMatrix.SetModelviewProjectionMatrix( );
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawBackground

void CMapOverlay::DrawBackground(const float afExtents[6])
{
    // set color
    (void) m_conColor.Set4f(0.0f, 0.0f, 0.0f, 0.75f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // fill vertex buffer with background square
    st_vector_vec3 vPoints;
#ifdef SPEEDTREE_UPVECTOR_Y
    vPoints.push_back(idv::Vec3(afExtents[3], afExtents[5]));
    vPoints.push_back(idv::Vec3(afExtents[0], afExtents[5]));
    vPoints.push_back(idv::Vec3(afExtents[0], afExtents[2]));
    vPoints.push_back(idv::Vec3(afExtents[3], afExtents[2]));
#else
    vPoints.push_back(idv::Vec3(afExtents[3], afExtents[4]));
    vPoints.push_back(idv::Vec3(afExtents[0], afExtents[4]));
    vPoints.push_back(idv::Vec3(afExtents[0], afExtents[1]));
    vPoints.push_back(idv::Vec3(afExtents[3], afExtents[1]));
#endif

    // make sure we don't overflow - if we do, cap it 
    int nNumPoints = CheckForOverflow(int(vPoints.size( )));

    // render the buffer
    if (!vPoints.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vPoints[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::TRIANGLE_FAN, 0, nNumPoints);
            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawGrid

void CMapOverlay::DrawGrid(const CSpeedTreeForest* pForest, const float afExtents[6], float fOpacity)
{
    // set color
    (void) m_conColor.Set4f(1.0f, 1.0f, 1.0f, fOpacity);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // fill vertex buffer with vert lines
    const float c_fLeft = afExtents[0];
    const float c_fRight = afExtents[3];
#ifdef SPEEDTREE_UPVECTOR_Y
    const float c_fTop = afExtents[5];
    const float c_fBottom = afExtents[2];
#else
    const float c_fTop = afExtents[4];
    const float c_fBottom = afExtents[1];
#endif

    st_vector_vec3 vPoints;
    for (int nCol = 0; nCol <= pForest->m_cCullEngine.m_nNumCellCols; ++nCol)
    {
        float x = c_fLeft + nCol * (c_fRight - c_fLeft) / pForest->m_cCullEngine.m_nNumCellCols;

        vPoints.push_back(idv::Vec3(x, c_fBottom, 0.0f));
        vPoints.push_back(idv::Vec3(x, c_fTop, 0.0f));
    }

    // fill vertex buffer with horz lines
    for (int nRow = 0; nRow <= pForest->m_cCullEngine.m_nNumCellRows; ++nRow)
    {
        float y = c_fBottom + nRow * (c_fTop - c_fBottom) / pForest->m_cCullEngine.m_nNumCellRows;

        vPoints.push_back(idv::Vec3(afExtents[0], y, 0.0f));
        vPoints.push_back(idv::Vec3(afExtents[3], y, 0.0f));
    }

    // make sure we don't blow up the m_cOverlayVB buffer
    int nNumPoints = CheckForOverflow(int(vPoints.size( )));

    // render the buffer
    if (!vPoints.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vPoints[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::LINES, 0, nNumPoints);
            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawFrustum

void CMapOverlay::DrawFrustum(const idv::Vec3 acFrustumPoints[5], const float afFrustumMin[3], const float afFrustumMax[3])
{
    // fill vertex buffer with frustum lines
    st_vector_vec3 vPoints;
    vPoints.push_back(Convert3d(acFrustumPoints[0]));
    vPoints.push_back(Convert3d(acFrustumPoints[1]));
    vPoints.push_back(Convert3d(acFrustumPoints[0]));
    vPoints.push_back(Convert3d(acFrustumPoints[2]));
    vPoints.push_back(Convert3d(acFrustumPoints[0]));
    vPoints.push_back(Convert3d(acFrustumPoints[3]));
    vPoints.push_back(Convert3d(acFrustumPoints[0]));
    vPoints.push_back(Convert3d(acFrustumPoints[4]));
    vPoints.push_back(Convert3d(acFrustumPoints[1]));
    vPoints.push_back(Convert3d(acFrustumPoints[2]));
    vPoints.push_back(Convert3d(acFrustumPoints[2]));
    vPoints.push_back(Convert3d(acFrustumPoints[3]));
    vPoints.push_back(Convert3d(acFrustumPoints[3]));
    vPoints.push_back(Convert3d(acFrustumPoints[4]));
    vPoints.push_back(Convert3d(acFrustumPoints[4]));
    vPoints.push_back(Convert3d(acFrustumPoints[1]));

    // add points for drawing ortho box
    int nOrthoOffset = int(vPoints.size( ));
#ifdef SPEEDTREE_UPVECTOR_Y
    vPoints.push_back(idv::Vec3(-afFrustumMin[0], afFrustumMin[2]));
    vPoints.push_back(idv::Vec3(-afFrustumMax[0], afFrustumMin[2]));
    vPoints.push_back(idv::Vec3(-afFrustumMax[0], afFrustumMax[2]));
    vPoints.push_back(idv::Vec3(-afFrustumMin[0], afFrustumMax[2]));
    vPoints.push_back(idv::Vec3(-afFrustumMin[0], afFrustumMin[2]));
#else
    vPoints.push_back(idv::Vec3(afFrustumMin[0], afFrustumMin[1]));
    vPoints.push_back(idv::Vec3(afFrustumMax[0], afFrustumMin[1]));
    vPoints.push_back(idv::Vec3(afFrustumMax[0], afFrustumMax[1]));
    vPoints.push_back(idv::Vec3(afFrustumMin[0], afFrustumMax[1]));
    vPoints.push_back(idv::Vec3(afFrustumMin[0], afFrustumMin[1]));
#endif

    // make sure we don't blow up the m_cOverlayVB buffer
    int nNumPoints = CheckForOverflow(int(vPoints.size( )));

    // render the buffer
    if (!vPoints.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vPoints[0], nNumPoints);

        // draw frustum
        (void) m_conColor.Set4f(1.0f, 1.0f, 0.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
        (void) m_cTechnique.CommitChanges( );
#endif
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::LINE_STRIP, 0, nNumPoints - 5);

            // draw frustum ortho outline
            (void) m_conColor.Set4f(1.0f, 1.0f, 0.0f, 0.45f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
            (void) m_cTechnique.CommitChanges( );
#endif
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::LINE_STRIP, nOrthoOffset, 5);

            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawActiveCells

void CMapOverlay::DrawActiveCells(const CSpeedTreeForest* pForest, const float afExtents[6], float fOpacity)
{
    const CSpeedTreeCullEngine* pCullEngine = &pForest->m_cCullEngine;

    // set color
    (void) m_conColor.Set4f(1.0f, 1.0f, 1.0f, fOpacity);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // fill vertex buffer with cells
    const float c_fLeft = afExtents[0];
    const float c_fRight = afExtents[3];
#ifdef SPEEDTREE_UPVECTOR_Y
    const float c_fTop = afExtents[5];
    const float c_fBottom = afExtents[2];
#else
    const float c_fTop = afExtents[4];
    const float c_fBottom = afExtents[1];
#endif

    const float c_fCellWidth = (c_fRight - c_fLeft) / pCullEngine->m_nNumCellCols;
    const float c_fCellHeight = (c_fTop - c_fBottom) / pCullEngine->m_nNumCellRows;

    st_vector_vec3 vPoints;
    int nNumCells = int(pCullEngine->m_vVisibleCells.size( ));
    for (int nCell = 0; nCell < nNumCells; ++nCell)
    {
        CSpeedTreeCullEngine::SCell* pCell = pCullEngine->m_vVisibleCells[nCell];
        if (!pCell->m_vTrees.empty( ))
        {
            float x = c_fLeft + pCell->m_nCol * c_fCellWidth;
            float y = c_fBottom + pCell->m_nRow * c_fCellHeight;

#ifdef SPEEDTREE_UPVECTOR_Y
            x = -x;
#endif

            // draw outline - a line_loop would be ideal, but not all platforms support it - we'll
            // use a line_strip where the first and last points are the same
            vPoints.push_back(idv::Vec3(x, y, 0.0f));
#ifdef SPEEDTREE_UPVECTOR_Y
            vPoints.push_back(idv::Vec3(x - c_fCellWidth, y, 0.0f));
            vPoints.push_back(idv::Vec3(x - c_fCellWidth, y + c_fCellHeight, 0.0f));
#else
            vPoints.push_back(idv::Vec3(x + c_fCellWidth, y, 0.0f));
            vPoints.push_back(idv::Vec3(x + c_fCellWidth, y + c_fCellHeight, 0.0f));
#endif
            vPoints.push_back(idv::Vec3(x, y + c_fCellHeight, 0.0f));
            vPoints.push_back(idv::Vec3(x, y, 0.0f));
        }
    }

    // make sure we don't overflow - if we do, cap it 
    int nNumPoints = CheckForOverflow(int(vPoints.size( )));

    // render the buffer
    if (!vPoints.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vPoints[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            int nNumCells = nNumPoints / 5;
            for (int i = 0; i < nNumCells; ++i)
                (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::LINE_STRIP, i * 5, 5);

            m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawBillboardTrees

void CMapOverlay::DrawBillboardTrees(const CSpeedTreeForest* pForest)
{
    const CSpeedTreeCullEngine* pCullEngine = &pForest->m_cCullEngine;

    // add billboards
    st_vector_vec3 vFullPoints;
    st_vector_vec3 vPartialPoint;
    for (int nCell = 0; nCell < int(pCullEngine->m_vVisibleCells.size( )); ++nCell)
    {
        CSpeedTreeCullEngine::SCell* pCell = pCullEngine->m_vVisibleCells[nCell];
        if (pCell->m_eLodStatus == CSpeedTreeCullEngine::LOD_ALL_BILLBOARDS)
        {
            for (int nTree = 0; nTree < int(pCell->m_vTrees.size( )); ++nTree)
            {
#ifdef SPEEDTREE_UPVECTOR_Y
                vFullPoints.push_back(idv::Vec3(-pCell->m_vTrees[nTree]->Pos( )[0], pCell->m_vTrees[nTree]->Pos( )[2]));
#else
                vFullPoints.push_back(idv::Vec3(pCell->m_vTrees[nTree]->Pos( )[0], pCell->m_vTrees[nTree]->Pos( )[1]));
#endif
            }
        }
        // in-between LOD batches and 3D trees
        else
        {
            for (int nTree = 0; nTree < int(pCell->m_vTrees.size( )); ++nTree)
            {
#ifdef SPEEDTREE_CULL_INDIVIDUAL_BILLBOARDS
                if (pCell->m_vTrees[nTree]->GetLod( ) == 0.0f && !pCell->m_vTrees[nTree]->IsCulled( ))
#else
                if (pCell->m_vTrees[nTree]->GetLod( ) == 0.0f)
#endif
                {
#ifdef SPEEDTREE_UPVECTOR_Y
                    vPartialPoint.push_back(idv::Vec3(-pCell->m_vTrees[nTree]->Pos( )[0], pCell->m_vTrees[nTree]->Pos( )[2]));
#else
                    vPartialPoint.push_back(idv::Vec3(pCell->m_vTrees[nTree]->Pos( )[0], pCell->m_vTrees[nTree]->Pos( )[1]));
#endif
                }
            }
        }
    }

    // full points
    {
        // make sure we don't overflow - if we do, cap it 
        int nNumPoints = CheckForOverflow(int(vFullPoints.size( )));

        // render the buffers
        if (!vFullPoints.empty( ))
        {
            // full points
            (void) m_conColor.Set4f(0.0f, 1.0f, 1.0f, 0.3f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
            (void) m_cTechnique.CommitChanges( );
#endif

            m_cVertexBuffer.SetBuffer((void*) &vFullPoints[0], nNumPoints);
            if (m_cVertexBuffer.BindVertexBuffer(true))
            {
                (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::POINTS, 0, nNumPoints);
                (void) m_cVertexBuffer.UnBindVertexBuffer(true);
            }
        }
    }

    // partial points
    {
        // make sure we don't overflow - if we do, cap it 
        int nNumPoints = CheckForOverflow(int(vPartialPoint.size( )));

        // render the buffers
        if (!vPartialPoint.empty( ))
        {
            // full points
            (void) m_conColor.Set4f(0.0f, 1.0f, 1.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
            (void) m_cTechnique.CommitChanges( );
#endif

            m_cVertexBuffer.SetBuffer((void*) &vPartialPoint[0], nNumPoints);
            if (m_cVertexBuffer.BindVertexBuffer(true))
            {
                (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::POINTS, 0, nNumPoints);
                (void) m_cVertexBuffer.UnBindVertexBuffer(true);
            }
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawMeshTrees

void CMapOverlay::DrawMeshTrees(CSpeedTreeForest* pForest)
{
    CSpeedTreeCullEngine* pCullEngine = &pForest->m_cCullEngine;

    // set color
    (void) m_conColor.Set4f(0.0f, 1.0f, 0.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // add 3d tree points to the vertex buffer
    st_vector_vec3 vPoints;
    st_vector_float vLods;
    for (int nBase = 0; nBase < pCullEngine->m_nNumBaseTrees; ++nBase)
    {
        const CSpeedTreeInstance* pTree = pCullEngine->First3dTree(nBase);
        while (pTree)
        {
#ifdef SPEEDTREE_UPVECTOR_Y
            vPoints.push_back(idv::Vec3(-pTree->Pos( )[0], pTree->Pos( )[2]));
#else
            vPoints.push_back(idv::Vec3(pTree->Pos( )[0], pTree->Pos( )[1]));
#endif
            vLods.push_back(pTree->GetLod( ));
            pTree = pCullEngine->Next3dTree( );
        }
    }

    // make sure we don't overflow - if we do, cap it 
    int nNumPoints = CheckForOverflow(int(vPoints.size( )));

    // render the buffer
    if (!vPoints.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vPoints[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            for (int i = 0; i < int(vPoints.size( )); ++i)
            {
                // fade from red (highest LOD) to green (lowest LOD)
                (void) m_conColor.Set4f(vLods[i], 1.0f - vLods[i], 0.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
                (void) m_cTechnique.CommitChanges( );
#endif

                (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::POINTS, i, 1);
            }
            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS

///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawLocalWindTrees

void CMapOverlay::DrawLocalWindTrees(CSpeedTreeForest* pForest)
{
    CSpeedTreeCullEngine* pCullEngine = &pForest->m_cCullEngine;

    // set color
    (void) m_conColor.Set4f(1.0f, 0.0f, 1.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // scan 3D trees, looking for those with a local wind effect association
    st_vector_vec3 vTrees;
    for (int nBase = 0; nBase < pCullEngine->m_nNumBaseTrees; ++nBase)
    {
        const CSpeedTreeInstance* pTree = pCullEngine->First3dTree(nBase);
        while (pTree)
        {
            if (pTree->GetLocalWind( ))
            {
#ifdef SPEEDTREE_UPVECTOR_Y
                vTrees.push_back(idv::Vec3(-pTree->Pos( )[0], pTree->Pos( )[2]));
#else
                vTrees.push_back(idv::Vec3(pTree->Pos( )[0], pTree->Pos( )[1]));
#endif
            }
            pTree = pCullEngine->Next3dTree( );
        }
    }

    // make sure we don't overflow - if we do, cap it 
    int nNumPoints = CheckForOverflow(int(vTrees.size( )));

    // render the buffer
    if (!vTrees.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vTrees[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::POINTS, 0, int(vTrees.size( )));
            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::DrawLocalWindSources

void CMapOverlay::DrawLocalWindSources(const st_vector_windsource& vSources)
{
    // set color
    (void) m_conColor.Set4f(1.0f, 1.0f, 0.0f, 1.0f);
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
    (void) m_cTechnique.CommitChanges( );
#endif

    // build crosshairs at each source
    st_vector_vec3 vCrosshairs(vSources.size( ) * 4);
    for (int i = 0; i < int(vSources.size( )); ++i)
    {
        const idv::Vec3& vPos = Convert3d(vSources[i]->Position( ));

        vCrosshairs[i * 4 + 0] = vPos + idv::Vec3(-100.0f, 0.0f, 0.0f);
        vCrosshairs[i * 4 + 1] = vPos + idv::Vec3(100.0f, 0.0f, 0.0f);
        vCrosshairs[i * 4 + 2] = vPos + idv::Vec3(0.0f, -100.0f, 0.0f);
        vCrosshairs[i * 4 + 3] = vPos + idv::Vec3(0.0f, 100.0f, 0.0f);
    }

    // make sure we don't overflow - if we do, cap it 
    int nNumPoints = CheckForOverflow(int(vCrosshairs.size( )));

    // render the buffer
    if (!vCrosshairs.empty( ))
    {
        m_cVertexBuffer.SetBuffer((void*) &vCrosshairs[0], nNumPoints);
        if (m_cVertexBuffer.BindVertexBuffer(true))
        {
            (void) m_cVertexBuffer.DrawArrays(CIdvInterleavedBuffer::LINES, 0, int(vCrosshairs.size( )));
            (void) m_cVertexBuffer.UnBindVertexBuffer(true);
        }
    }
}

#endif // SPEEDTREE_LOCAL_WIND_EFFECTS


///////////////////////////////////////////////////////////////////////  
//  CMapOverlay::CheckForOverflow

int CMapOverlay::CheckForOverflow(int nNumPoints)
{
    // make sure we don't overflow - if we do, cap it 
    if (nNumPoints > c_nMaxOverlayBufferVerts)
    {
        IdvWarning("# of points overflows overlay vertex buffer [%d > %d]", nNumPoints, c_nMaxOverlayBufferVerts);
        nNumPoints = c_nMaxOverlayBufferVerts;
    }

    return nNumPoints;
}

#endif // SPEEDTREE_EXTRAS
