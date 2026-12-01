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
#ifdef SPEEDTREE_OPENGL
#include "IdvOpenGL.h"
#endif
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#include "IdvDirectX9.h"
#include <D3dx9shader.h>
#endif
#include <cassert>
#include "stl_vector.h"
#include "SpeedTreeMemory.h"
#ifdef _XBOX
#include <fxl.h>
#endif


// forward references
class CIdvTexture;


///////////////////////////////////////////////////////////////////////  
//  class CIdvConstant

class CIdvConstant
{
public:
friend  class CIdvEffect;
friend  class CIdvTechnique;

                            CIdvConstant(st_string strName = st_string("Uninitialized"));
virtual                     ~CIdvConstant( );

        bool                Set1f(float x) const;
        bool                Set2f(float x, float y) const;
        bool                Set2fv(const float afValues[2]) const;
        bool                Set3f(float x, float y, float z) const;
        bool                Set3fv(const float afValues[3]) const;
        bool                Set3fvPlus1f(const float afValues[3], float w) const;
        bool                Set4f(float x, float y, float z, float w) const;
        bool                Set4fv(const float afValues[4]) const;
        bool                SetArray4f(const float* pArray, int nSize, int nOffset = 0) const;
        bool                SetMatrix(const float afMatrix[16]) const;
        bool                SetMatrixTranspose(const float afMatrix[16]) const;
        bool                SetMatrixIndex(const float afMatrix[16], int nIndex) const;
        bool                SetMatrix4x4Array(const float* pMatrixArray, int nNumMatrices) const;
        bool                SetModelviewProjectionMatrix(const float* pNewMatrix = NULL) const; // if NULL, internal value is used, set by UpdateModelviewProjectionMatrix()
static  void                UpdateModelviewProjectionMatrix(const float afProjectionMatrix[16], const float afModelviewMatrix[16]);
static  const float*        GetModelviewProjectionMatrix(void);
        bool                SetTexture(const CIdvTexture& cTexture, int nSamplerIndex = 0) const;

        bool                IsValid(void) const;
        void                SetName(const st_string& strName)   { m_strName = strName; }
        const st_string&    GetName(void) const                 { return m_strName; }

private:
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLEffect*          m_pDxEffect;
        FXLHANDLE           m_hParameter;
    #else
        LPD3DXEFFECT        m_pDxEffect;
        D3DXHANDLE          m_hParameter;
    #endif
static  D3DXMATRIX          m_matModelviewProjectionMatrix;
#endif
#ifdef SPEEDTREE_OPENGL
        CGparameter         m_pParameter;
static  idv::Transform      m_cModelviewProjectionMatrix;
#endif
        st_string           m_strName;
};


///////////////////////////////////////////////////////////////////////  
//  class CIdvTechnique

class CIdvTechnique
{
public:
friend  class CIdvEffect;

                            CIdvTechnique(st_string strName = st_string("Uninitialized"));
virtual                     ~CIdvTechnique( );

        bool                Begin(int nPass = 0);
        bool                End(void);
        bool                IsValid(void) const;
        const st_string&    Name(void) const        { return m_strName; }

        bool                CommitChanges(void) const;
#if defined(SPEEDTREE_OPENGL) && !defined(SPEEDTREE_LOAD_BINARY_SHADERS)
        bool                QueryPrograms(const char* pVertexShader, const char* pPixelShader);
#endif

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
        enum EShaderType
        {
            VERTEX_SHADER,
            PIXEL_SHADER
        };
        st_string           LoadBinary(const st_string& strShaderFile, const st_string& stVertexShader, const st_string& stPixelShader);
        bool                GetConstant(CIdvConstant& cConstant, const char* pName, EShaderType eShaderType = VERTEX_SHADER) const;
#endif

private:
        st_string           m_strName;

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
        CGprogram           m_cgVertexShader;
        CGprogram           m_cgPixelShader;
#else

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLEffect*          m_pDxEffect;
        FXLHANDLE           m_hTechnique;
    #else
        LPD3DXEFFECT        m_pDxEffect;
        D3DXHANDLE          m_hTechnique;
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        CGtechnique         m_pTechnique;
        CGpass              m_pPass;
        CGprogram           m_cgEffectVertexShader; // used for deferred parameter settings
        CGprogram           m_cgEffectPixelShader;  // used for deferred parameter settings
#endif

#endif
};


///////////////////////////////////////////////////////////////////////  
//  class CIdvEffect

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
class CIdvEffect
{
public:
                            CIdvEffect( );
virtual                     ~CIdvEffect( );

        st_string           Load(const st_string& stFilename, const st_vector_string& vShaderDefines);

        CIdvTechnique       GetTechnique(const char* pName, const char* pFailureHint = NULL) const;
        bool                GetConstant(CIdvConstant& cConstant, const char* pName) const;

        void                Release(void);

#ifdef SPEEDTREE_OPENGL
static  void                PrintCgContextPrograms(void);
static  CGcontext           Context(void)                                   { return m_pContext; }
#endif

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        void                OnResetDevice(void)                             { if (m_pDxEffect) m_pDxEffect->OnResetDevice( ); }
        void                OnLostDevice(void)                              { if (m_pDxEffect) m_pDxEffect->OnLostDevice( ); }
static  void                SetDevice(LPDIRECT3DDEVICE9 pDx)                { m_pDx = pDx; }
static  LPDIRECT3DDEVICE9   GetDevice(void)                                 { return m_pDx; }
#endif

private:
#ifdef PS3
        st_string           CreatePS3Effect(void);
#endif
        st_string           m_strFilename;

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        st_string           LoadShaderFxLite(const st_string& strFilename, const st_vector_string& vShaderDefines);
        FXLEffect*          m_pDxEffect;
    #else
        st_string           LoadShaderDirectX(const st_string& strFilename, const st_vector_string& vShaderDefines);
        LPD3DXEFFECT        m_pDxEffect;
    #endif
static  LPDIRECT3DDEVICE9   m_pDx;
#endif
#ifdef SPEEDTREE_OPENGL
        st_string           LoadShaderOpenGL(const st_string& strFilename, const st_vector_string& vShaderDefines);
        CGeffect            m_pCgEffect;
static  CGcontext           m_pContext;
static  int                 m_nContextRefCount;
#endif

        ///////////////////////////////////////////////////////////////////////  
        //  Caching mechanism

static  int                 SearchCache(const st_string& strFilename);

        struct SCacheEntry
        {
            SCacheEntry( ) :
                m_nRefCount(0),
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
                m_pDxEffect(NULL)
#endif
#ifdef SPEEDTREE_OPENGL
                m_pCgEffect(NULL)
#endif
            {
            }

            st_string           m_strFilename;
            int                 m_nRefCount;
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
            FXLEffect*          m_pDxEffect;
    #else
            LPD3DXEFFECT        m_pDxEffect;
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
            CGeffect            m_pCgEffect;
#endif
        };


        ///////////////////////////////////////////////////////////////////////  
        //  SpeedTree memory management
        //
        //  Used to capture heap allocations in STL containers to report back to
        //  SpeedTreeRT's allocation mechanism

        // define vector<SCacheEntry>
        DefineAllocator(st_allocator_shadercache);
        typedef std::vector<SCacheEntry, st_allocator_shadercache<SCacheEntry> > st_vector_shadercache;

static  st_vector_shadercache*  m_pCache;
};
#endif // !SPEEDTREE_LOAD_BINARY_SHADERS

