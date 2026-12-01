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

#include "IdvGlobal.h"
#include "IdvShaderManager.h"
#include "IdvTexture.h"
#include "IdvFilename.h"
#include "SpeedTreeTimeTracker.h"
#if defined(WIN32)
#include "direct.h"
#endif
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Static members

#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
CIdvEffect::st_vector_shadercache* CIdvEffect::m_pCache = NULL;
#endif

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
LPDIRECT3DDEVICE9 CIdvEffect::m_pDx = NULL;
D3DXMATRIX CIdvConstant::m_matModelviewProjectionMatrix;
#endif

#ifdef SPEEDTREE_OPENGL
#ifndef SPEEDTREE_LOAD_BINARY_SHADERS
CGcontext CIdvEffect::m_pContext = NULL;
int CIdvEffect::m_nContextRefCount = 0;
#endif // SPEEDTREE_LOAD_BINARY_SHADERS
idv::Transform CIdvConstant::m_cModelviewProjectionMatrix;
#endif // SPEEDTREE_OPENGL

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
#ifdef PS3
#define VertexProfile cgGLGetLatestProfile(CG_GL_VERTEX) // CG_PROFILE_SCE_FP_RSX 
#define FragmentProfile cgGLGetLatestProfile(CG_GL_FRAGMENT) // CG_PROFILE_SCE_VP_RSX
#else
#define VertexProfile CG_PROFILE_VP40
#define FragmentProfile CG_PROFILE_FP40
#endif
#endif


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::CIdvTechnique

CIdvTechnique::CIdvTechnique(st_string strName)
    : m_strName(strName)
#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
    , m_cgVertexShader(NULL)
    , m_cgPixelShader(NULL)
#else
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    , m_pDxEffect(NULL)
    , m_hTechnique(NULL)
#endif
#ifdef SPEEDTREE_OPENGL
    , m_pTechnique(NULL)
    , m_pPass(NULL)
    , m_cgEffectVertexShader(NULL)
    , m_cgEffectPixelShader(NULL)
#endif
#endif // SPEEDTREE_LOAD_BINARY_SHADERS
{
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::~CIdvTechnique

CIdvTechnique::~CIdvTechnique( )
{
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::Begin

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
bool CIdvTechnique::Begin(int)
#else
bool CIdvTechnique::Begin(int nPass)
#endif
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
        cgGLEnableProfile(VertexProfile);
        cgGLBindProgram(m_cgVertexShader);
        cgGLEnableProfile(FragmentProfile);
        cgGLBindProgram(m_cgPixelShader);

        bSuccess = true;
#else
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->BeginTechnique(m_hTechnique, 0);
        m_pDxEffect->BeginPassFromIndex(nPass);
        bSuccess = true;
    #else
        if (SUCCEEDED(m_pDxEffect->SetTechnique(m_hTechnique)))
        {
            unsigned int uiNumPasses = 0;
            if (SUCCEEDED(m_pDxEffect->Begin(&uiNumPasses, 0)))
            {
                if (nPass < int(uiNumPasses))
                {
                    if (SUCCEEDED(m_pDxEffect->BeginPass(nPass)))
                        bSuccess = true;
                }
                else
                    IdvError("CIdvTechnique::Begin, only %d passes defined, cannot bind pass %d", uiNumPasses, nPass);
            }
        }
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        m_pPass = cgGetFirstPass(m_pTechnique);
        for (int i = 0; i < nPass; ++i)
            m_pPass = cgGetNextPass(m_pPass);

        if (m_pPass)
        {
            cgSetPassState(m_pPass);
            bSuccess = true;
        }
        else
            IdvError("CIdvTechnique::Begin, pass %d failure", nPass);
#endif
#endif // SPEEDTREE_LOAD_BINARY_SHADERS
    }
    if (!bSuccess)
        IdvError("CIdvTechnique::Begin() failed for [%s]", Name( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::Begin

bool CIdvTechnique::End(void)
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
        bSuccess = true;
#else // SPEEDTREE_LOAD_BINARY_SHADERS
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->EndPass( );
        m_pDxEffect->EndTechnique( );
        bSuccess = true;
    #else
        if (SUCCEEDED(m_pDxEffect->EndPass( )))
        {
            if (SUCCEEDED(m_pDxEffect->End( )))
            {
                bSuccess = true;
            }
        }
    #endif
#endif // defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#ifdef SPEEDTREE_OPENGL
        m_pPass = NULL;
        bSuccess = true; // cgResetPassState returns no error code
#endif // SPEEDTREE_OPENGL
#endif // SPEEDTREE_LOAD_BINARY_SHADERS
    }
    if (!bSuccess)
        IdvError("CIdvTechnique::End() failed\n");

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::IsValid

bool CIdvTechnique::IsValid(void) const
{
#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
    return m_cgVertexShader && m_cgPixelShader;
#else // SPEEDTREE_LOAD_BINARY_SHADERS
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    return m_hTechnique != NULL && m_pDxEffect != NULL;
#endif
#ifdef SPEEDTREE_OPENGL
    return m_pTechnique != NULL;
#endif
#endif // SPEEDTREE_LOAD_BINARY_SHADERS
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::CommitChanges

bool CIdvTechnique::CommitChanges(void) const
{
    bool bSuccess = false;

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
    m_pDxEffect->Commit( );
    bSuccess = true;
#else
    bSuccess = SUCCEEDED(m_pDxEffect->CommitChanges( ));
#endif
#endif

#if defined (SPEEDTREE_OPENGL) && defined(SPEEDTREE_CG_DEFERRED_CONSTANTS) && !defined(PS3)
    st_assert(m_cgEffectVertexShader && m_cgEffectPixelShader);

    cgUpdateProgramParameters(m_cgEffectVertexShader);
    cgUpdateProgramParameters(m_cgEffectPixelShader);

    // on some systems, a more heavy-handed approach is needed
    //cgGLBindProgram(m_cgEffectVertexShader);
    //cgGLBindProgram(m_cgEffectPixelShader);

    bSuccess = true;
#endif

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::QueryPrograms

#if defined(SPEEDTREE_OPENGL) && !defined(SPEEDTREE_LOAD_BINARY_SHADERS)
bool CIdvTechnique::QueryPrograms(const char* pVertexShader, const char* pPixelShader)
{
    m_cgEffectVertexShader = NULL;
    m_cgEffectPixelShader = NULL;

    CGprogram cgProgram = cgGetFirstProgram(CIdvEffect::Context( ));
    while (cgProgram && (!m_cgEffectVertexShader || !m_cgEffectPixelShader))
    {
        const char* pEntryPoint = cgGetProgramString(cgProgram, CG_PROGRAM_ENTRY);

        if (strcmp(pEntryPoint, pVertexShader) == 0)
            m_cgEffectVertexShader = cgProgram;
        else if (strcmp(pEntryPoint, pPixelShader) == 0)
            m_cgEffectPixelShader = cgProgram;

        cgProgram = cgGetNextProgram(cgProgram);
    }

    return (m_cgEffectVertexShader && m_cgEffectPixelShader);
}
#endif


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::LoadBinary

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
st_string CIdvTechnique::LoadBinary(const st_string& strShaderFile, const st_string& strVertexShader, const st_string& strPixelShader)
{
    // error code
    st_string strError;

    // set name
    m_strName = IdvNoPath(strVertexShader) + "/" + IdvNoPath(strPixelShader);

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::SHADER, IdvFormatString("Loading shaders [%s]", m_strName.c_str( )));
#endif

    // make sure the shader file exists
    if (!IdvFileExists(strShaderFile.c_str( )))
        strError = IdvFormatString("Failed to load binary shader file: [%s] - file most likely missing or wrong path", strShaderFile.c_str( ));
    else
    {
        static CGcontext s_cgContext = NULL;
        if (!s_cgContext)
        {
            s_cgContext = cgCreateContext( );
            if (!s_cgContext)
                IdvError("Failed to create the CG context\n");
        }

        // load the vertex shader
        if (!strVertexShader.empty( ))
        {
            m_cgVertexShader = cgCreateProgramFromFile(s_cgContext, CG_BINARY, strShaderFile.c_str( ), VertexProfile, strVertexShader.c_str( ), NULL);
            CGerror cgError = cgGetError( );
            if (!m_cgVertexShader)
            {
                strError = IdvFormatString("Failed to load vertex shader [%s], Cg error code %d (%s)\n", strVertexShader.c_str( ), cgError, cgGetErrorString(cgError)); 
                IdvError(strError.c_str( ));
                m_cgVertexShader = NULL;
            }
            else
            {
                IdvReport("   shader: [%s] from [%s]\n", strVertexShader.c_str( ), strShaderFile.c_str( ));
                cgGLLoadProgram(m_cgVertexShader);
                cgGLEnableProfile(VertexProfile);
            }
        }

        // load the pixel shader
        if (!strPixelShader.empty( ) && strError.empty( ))
        {
            m_cgPixelShader = cgCreateProgramFromFile(s_cgContext, CG_BINARY, strShaderFile.c_str( ), FragmentProfile, strPixelShader.c_str( ), NULL);
            CGerror cgError = cgGetError( );
            if (!m_cgPixelShader)
            {
                strError = IdvFormatString("Failed to load pixel shader[%s], Cg error code %d (%s)\n", strPixelShader.c_str( ), cgError, cgGetErrorString(cgError));
                IdvError(strError.c_str( ));
                m_cgPixelShader = NULL;
            }
            else
            {
                IdvReport("   shader: [%s] from [%s]\n", strVertexShader.c_str( ), strShaderFile.c_str( ));
                cgGLLoadProgram(m_cgPixelShader);
                cgGLEnableProfile(FragmentProfile);
            }
        }
    }

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::SHADER, IdvFormatString("Loading shaders [%s]", m_strName.c_str( )));
#endif

    return strError;
}
#endif // SPEEDTREE_LOAD_BINARY_SHADERS


///////////////////////////////////////////////////////////////////////  
//  CIdvTechnique::GetConstant

#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
bool CIdvTechnique::GetConstant(CIdvConstant& cConstant, const char* pName, EShaderType eShaderType) const
{
    bool bSuccess = false;

    cConstant.SetName(pName);

    if (eShaderType == VERTEX_SHADER)
    {
        if (m_cgVertexShader)
            cConstant.m_pParameter = cgGetNamedParameter(m_cgVertexShader, pName);
    }
    else
    {
        if (m_cgPixelShader)
            cConstant.m_pParameter = cgGetNamedParameter(m_cgPixelShader, pName);
    }

    // if it failed, report why
    if (!cConstant.m_pParameter)
    {
        IdvError("Failed to find %s shader constant [%s] in [%s]", 
            eShaderType == VERTEX_SHADER ? "vertex" : "pixel", pName, m_strName.c_str( ));

        // append Cg error is there is one
        CGerror cgError = cgGetError( );
        if (cgError != CG_NO_ERROR)
            IdvError(", Cg error: [%s]", cgGetErrorString(cgError));
        IdvError(" \n");
    }
    else
        bSuccess = true;

    return bSuccess;
}

#endif // !SPEEDTREE_LOAD_BINARY_SHADERS


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::CIdvConstant

CIdvConstant::CIdvConstant(st_string strName) :
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
      m_pDxEffect(NULL)
    , m_hParameter(NULL)
#endif
#ifdef SPEEDTREE_OPENGL
      m_pParameter(NULL)
#endif
    , m_strName(strName)
{
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::~CIdvConstant

CIdvConstant::~CIdvConstant( )
{
#ifdef SPEEDTREE_OPENGL
    if (m_pParameter)
        cgDestroyParameter(m_pParameter);
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::IsValid

bool CIdvConstant::IsValid(void) const
{
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    return m_hParameter != NULL && m_pDxEffect != NULL;
#endif
#ifdef SPEEDTREE_OPENGL
    return m_pParameter != NULL;
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set1f

bool CIdvConstant::Set1f(float x) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->SetFloat(m_hParameter, x);
        bSuccess = true;
    #else
        bSuccess = SUCCEEDED(m_pDxEffect->SetFloat(m_hParameter, x));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter1f(m_pParameter, x);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set1f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set2f

bool CIdvConstant::Set2f(float x, float y) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { x, y, 0.0f, 0.0f };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
    #else
        D3DXVECTOR4 vVector(x, y, 0.0f, 0.0f); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter2f(m_pParameter, x, y);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set2f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set2fv

bool CIdvConstant::Set2fv(const float afValues[2]) const
{
    bool bSuccess = false;

    st_assert(afValues);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { afValues[0], afValues[1], 0.0f, 0.0f };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
    #else
        D3DXVECTOR4 vVector(afValues[0], afValues[1], 0.0f, 0.0f); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter2fv(m_pParameter, afValues);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set2fv() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set3f

bool CIdvConstant::Set3f(float x, float y, float z) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { x, y, z, 0.0f };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
    #else
        D3DXVECTOR4 vVector(x, y, z, 0.0f); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter3f(m_pParameter, x, y, z);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set3f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set3fv

bool CIdvConstant::Set3fv(const float afValues[3]) const
{
    bool bSuccess = false;

    st_assert(afValues);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { afValues[0], afValues[1], afValues[2], 0.0f };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
    #else
        D3DXVECTOR4 vVector(afValues[0], afValues[1], afValues[2], 0.0f); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter3fv(m_pParameter, afValues);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set3fv() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set3fvPlus1f

bool CIdvConstant::Set3fvPlus1f(const float afValues[3], float w) const
{
    bool bSuccess = false;

    st_assert(afValues);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { afValues[0], afValues[1], afValues[2], w };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
#else
        D3DXVECTOR4 vVector(afValues[0], afValues[1], afValues[2], w); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
#endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter4f(m_pParameter, afValues[0], afValues[1], afValues[2], w);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set3fvPlus1f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set4f

bool CIdvConstant::Set4f(float x, float y, float z, float w) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLVECTOR vVector = { x, y, z, w };
        m_pDxEffect->SetVector(m_hParameter, vVector);
        bSuccess = true;
    #else
        D3DXVECTOR4 vVector(x, y, z, w); 
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, &vVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter4f(m_pParameter, x, y, z, w);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set4f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::Set4fv

bool CIdvConstant::Set4fv(const float afValues[4]) const
{
    bool bSuccess = false;

    st_assert(afValues);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->SetVectorF(m_hParameter, afValues);
        bSuccess = true;
    #else
        const D3DXVECTOR4* pVector = reinterpret_cast<const D3DXVECTOR4*>(afValues);
        bSuccess = SUCCEEDED(m_pDxEffect->SetVector(m_hParameter, pVector));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetParameter4fv(m_pParameter, afValues);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set4fv() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetArray4f

bool CIdvConstant::SetArray4f(const float* pArray, int nSize, int nOffset) const
{
    bool bSuccess = false;

    st_assert(pArray);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLHANDLE hElement = (nOffset > 0) ? m_pDxEffect->GetElementHandle(m_hParameter, nOffset) : m_hParameter;
        if (hElement)
        {
            m_pDxEffect->SetVectorArrayF(hElement, pArray, nSize);
            bSuccess = true;
        }
    #else
        D3DXHANDLE hParameter = (nOffset > 0) ? m_pDxEffect->GetParameterElement(m_hParameter, nOffset) : m_hParameter;
        if (hParameter)
            bSuccess = SUCCEEDED(m_pDxEffect->SetVectorArray(hParameter, (const D3DXVECTOR4*) pArray, nSize));
    #endif
#endif

#ifdef SPEEDTREE_OPENGL

    #ifdef PS3
        cgGLSetParameterArray4f(m_pParameter, nOffset, nSize, pArray);
    #else
        // alternate code (cgGLSetParameterArray4f() hasn't been reliable in the Windows version of Cg);
        // when cgGLSetParameterArray4f() doesn't work correctly, the symptom is largely unanimated leaf cards
        for (int i = 0; i < nSize; ++i)
        {
            CGparameter pElement = cgGetArrayParameter(m_pParameter, i + nOffset);
            cgGLSetParameter4fv(pElement, pArray + i * 4);
        }
    #endif

        bSuccess = true;
#endif
    }
    else
        IdvWarning("Set4f() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetMatrix

bool CIdvConstant::SetMatrix(const float afMatrix[16]) const
{
    bool bSuccess = false;

    st_assert(afMatrix);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        D3DXMATRIX cMatrix(afMatrix);
        D3DXMatrixTranspose(&cMatrix, &cMatrix);
        m_pDxEffect->SetMatrixF(m_hParameter, cMatrix);
        bSuccess = true;
    #else
        D3DXMATRIX cMatrix(afMatrix);
        bSuccess = SUCCEEDED(m_pDxEffect->SetMatrixTranspose(m_hParameter, &cMatrix)); 
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetMatrixParameterfc(m_pParameter, afMatrix);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("SetMatrix() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetMatrixTranspose

bool CIdvConstant::SetMatrixTranspose(const float afMatrix[16]) const
{
    bool bSuccess = false;

    st_assert(afMatrix);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->SetMatrixF(m_hParameter, afMatrix);
        bSuccess = true;
    #else
        D3DXMATRIX cMatrix(afMatrix);
        bSuccess = SUCCEEDED(m_pDxEffect->SetMatrix(m_hParameter, &cMatrix)); 
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetMatrixParameterfr(m_pParameter, afMatrix);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("SetMatrix() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetMatrixIndex

bool CIdvConstant::SetMatrixIndex(const float afMatrix[16], int nIndex) const
{
    bool bSuccess = false;

    st_assert(afMatrix);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        FXLHANDLE hElement = m_pDxEffect->GetElementHandle(m_hParameter, nIndex);
        st_assert(hElement);
        m_pDxEffect->SetMatrixF(hElement, afMatrix);
        bSuccess = true;
    #else
        D3DXMATRIX cMatrix(afMatrix);
        D3DXHANDLE hElement = m_pDxEffect->GetParameterElement(m_hParameter, nIndex);
        st_assert(hElement);
        bSuccess = SUCCEEDED(m_pDxEffect->SetMatrix(hElement, &cMatrix)); 
    #endif
#endif
#ifdef SPEEDTREE_OPENGL

#ifdef PS3
        cgGLSetMatrixParameterArrayfr(m_pParameter, nIndex, 1, afMatrix);
#else
        // alternate code (cgGLSetParameterArray4f wasn't reliable in Cg 1.5 beta 2)
        CGparameter pElement = cgGetArrayParameter(m_pParameter, nIndex);
        cgGLSetMatrixParameterfr(pElement, afMatrix);
#endif
        bSuccess = true;
#endif
    }
    else
        IdvWarning("SetMatrixIndex() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetMatrix4x4Array

bool CIdvConstant::SetMatrix4x4Array(const float* pMatrixArray, int nNumMatrices) const
{
    bool bSuccess = false;

    st_assert(pMatrixArray);
    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->SetMatrixArrayF(m_hParameter, pMatrixArray, nNumMatrices);
        bSuccess = true;
#else
        bSuccess = SUCCEEDED(m_pDxEffect->SetMatrixArray(m_hParameter, (const D3DXMATRIX*) pMatrixArray, nNumMatrices));
#endif
#endif
#ifdef SPEEDTREE_OPENGL
        cgGLSetMatrixParameterArrayfr(m_pParameter, 0, nNumMatrices, pMatrixArray);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("SetMatrix4x4Array() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::SetModelviewProjectionMatrix

bool CIdvConstant::SetModelviewProjectionMatrix(const float* pNewMatrix) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
        if (pNewMatrix)
            m_matModelviewProjectionMatrix = D3DXMATRIX(pNewMatrix);

    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        m_pDxEffect->SetMatrixF(m_hParameter, m_matModelviewProjectionMatrix);
        bSuccess = true;
    #else
        bSuccess = SUCCEEDED(m_pDxEffect->SetMatrix(m_hParameter, &m_matModelviewProjectionMatrix));
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
        if (pNewMatrix)
            m_cModelviewProjectionMatrix.Set(pNewMatrix);

        cgGLSetMatrixParameterfc(m_pParameter, (const float*) m_cModelviewProjectionMatrix.m_afData);
        bSuccess = true;
#endif
    }
    else
        IdvWarning("SetModelviewProjectionMatrix() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::UpdateModelviewProjectionMatrix

void CIdvConstant::UpdateModelviewProjectionMatrix(const float afProjectionMatrix[16], const float afModelviewMatrix[16])
{
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    D3DXMATRIX matTmp;
    D3DXMatrixMultiply(&matTmp, (D3DXMATRIX*) afModelviewMatrix, (D3DXMATRIX*) afProjectionMatrix);
    D3DXMatrixTranspose(&m_matModelviewProjectionMatrix, &matTmp);
#endif
#ifdef SPEEDTREE_OPENGL
    idv::Transform cProjection, cModelview;
    cProjection.Set(afProjectionMatrix);
    cModelview.Set(afModelviewMatrix);
    m_cModelviewProjectionMatrix = cModelview * cProjection;
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::GetModelviewProjectionMatrix

const float* CIdvConstant::GetModelviewProjectionMatrix(void)
{
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    return (const float*) m_matModelviewProjectionMatrix;
#endif

#ifdef SPEEDTREE_OPENGL
    return (const float*) m_cModelviewProjectionMatrix;
#endif
}


///////////////////////////////////////////////////////////////////////  
//  CIdvConstant::UpdateModelviewProjectionMatrix

bool CIdvConstant::SetTexture(const CIdvTexture& cTexture, int nSamplerIndex) const
{
    bool bSuccess = false;

    if (IsValid( ))
    {
#ifdef SPEEDTREE_LOAD_BINARY_SHADERS
        cgGLSetTextureParameter(m_pParameter, cTexture.GetOpenGLTexture( ));
        cgGLEnableTextureParameter(m_pParameter);
#else
    #ifdef SPEEDTREE_DIRECTX9
        st_unreferenced_parameter(nSamplerIndex);
        bSuccess = SUCCEEDED(m_pDxEffect->SetTexture(m_hParameter, cTexture.GetDx9Texture( )));
    #endif
    #ifdef _XBOX
        #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
            m_pDxEffect->SetSampler(m_hParameter, cTexture.GetDx9Texture( ));
        #endif
        cTexture.Bind(nSamplerIndex);
    #endif

    #if defined(SPEEDTREE_OPENGL) && !defined(PS3)
        st_unreferenced_parameter(nSamplerIndex);
        cgGLSetupSampler(m_pParameter, cTexture.GetOpenGLTexture( ));
        bSuccess = true;
    #endif
#endif
    }
    else
        IdvWarning("SetTexture() failure for [%s]", GetName( ).c_str( ));

    return bSuccess;
}


#ifndef SPEEDTREE_LOAD_BINARY_SHADERS

///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::CIdvEffect

CIdvEffect::CIdvEffect( )
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    : m_pDxEffect(NULL)
#endif
#ifdef SPEEDTREE_OPENGL
    : m_pCgEffect(NULL)
#endif
{
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::~CIdvEffect

CIdvEffect::~CIdvEffect( )
{
    Release( );
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::Load
//
//  Return string contains error description, blank is successful

st_string CIdvEffect::Load(const st_string& strFilename, const st_vector_string& vShaderDefines)
{
    st_string strErrors;

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::SHADER, IdvFormatString("Loading shader [%s]", IdvNoPath(strFilename).c_str( )));
#endif

    // search the cache first
    m_strFilename = strFilename;
    if (!strFilename.empty( ))
    {
        // use SPEEDTREE_SHADER_CACHE with extreme care as it will only work when each of the forests
        // that are sharing the cached shaders have the same total number of 360 degree billboards, other
        // it will crash in CIdvConstant::SetArray4f() during the billboard renders
#ifdef SPEEDTREE_SHADER_CACHE
        int nCacheIndex = SearchCache(strFilename);
#else
        int nCacheIndex = -1; // if disabled, cache search will always fail
#endif
        if (nCacheIndex < 0)
        {
            // was not in the cache, so we'll have to load it
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    #if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
            strErrors = LoadShaderFxLite(strFilename, vShaderDefines);
    #else
            strErrors = LoadShaderDirectX(strFilename, vShaderDefines);
    #endif
#endif
#ifdef SPEEDTREE_OPENGL
            strErrors = LoadShaderOpenGL(strFilename, vShaderDefines);
#endif

            // if no errors, save in cache for possible future use
            if (strErrors.empty( ))
            {
                if (!m_pCache)
                    m_pCache = new ("CIdvEffect::st_vector_shadercache") st_vector_shadercache;

                SCacheEntry sNewEntry;
                sNewEntry.m_nRefCount = 1;
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
                sNewEntry.m_pDxEffect = m_pDxEffect;
#endif
#ifdef SPEEDTREE_OPENGL
                sNewEntry.m_pCgEffect = m_pCgEffect;
#endif
                sNewEntry.m_strFilename = strFilename;
                m_pCache->push_back(sNewEntry);
            }
        }
        else
        {
            // was in the cache, so use it
            (*m_pCache)[nCacheIndex].m_nRefCount++;
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
            m_pDxEffect = (*m_pCache)[nCacheIndex].m_pDxEffect;
            st_assert(m_pDxEffect);
#endif
#ifdef SPEEDTREE_OPENGL
            m_pCgEffect = (*m_pCache)[nCacheIndex].m_pCgEffect;
            st_assert(m_pCgEffect);
#endif
        }
    }

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::SHADER, IdvFormatString("Loading shader [%s]", IdvNoPath(strFilename).c_str( )));
#endif

    return strErrors;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::GetTechnique

CIdvTechnique CIdvEffect::GetTechnique(const char* pName, const char* pFailureHint) const
{
    CIdvTechnique cTechnique;

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    st_unreferenced_parameter(pFailureHint);
    if (m_pDxEffect)
    {
        cTechnique.m_pDxEffect = m_pDxEffect;
        cTechnique.m_strName = pName;
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        cTechnique.m_hTechnique = m_pDxEffect->GetTechniqueHandle(pName);
#else
        cTechnique.m_hTechnique = m_pDxEffect->GetTechniqueByName(pName);
#endif
    }
#endif
#ifdef SPEEDTREE_OPENGL
    if (m_pCgEffect)
    {
        cTechnique.m_pTechnique = cgGetNamedTechnique(m_pCgEffect, pName);
        if (cTechnique.m_pTechnique)
        {
            if (cgValidateTechnique(cTechnique.m_pTechnique) == CG_FALSE)
            {
                st_string strMessage = IdvFormatString("Shader [%s] validation failed", pName);
                if (pFailureHint)
                    strMessage += IdvFormatString(" (%s)", pFailureHint);
                IdvError(strMessage.c_str( ));
            }
            else
            {
                cTechnique.m_strName = pName;
            }
        }
    }

#endif

    return cTechnique;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::GetConstant

bool CIdvEffect::GetConstant(CIdvConstant& cParameter, const char* pName) const
{
    bool bSuccess = false;

    cParameter.SetName(IdvNoPath(m_strFilename) + "::" + pName);

#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
    if (m_pDxEffect)
    {
        cParameter.m_pDxEffect = m_pDxEffect;
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)
        cParameter.m_hParameter = m_pDxEffect->GetParameterHandle(pName);
#else
        cParameter.m_hParameter = m_pDxEffect->GetParameterByName(NULL, pName);
#endif
        if (cParameter.m_hParameter)
            bSuccess = true;
        else
            IdvWarning("Failed to find FX constant [%s]\n", cParameter.m_strName.c_str( ));
    }
#endif
#ifdef SPEEDTREE_OPENGL
    if (m_pCgEffect)
    {
        cParameter.m_pParameter = cgGetNamedEffectParameter(m_pCgEffect, pName);
        if (!cParameter.m_pParameter)
            IdvWarning("Failed to find Cg constant [%s]\n", pName);
        else
            bSuccess = true;
    }
    else
        IdvWarning("Failed to find Cg constant [%s], invalid effect\n", pName);
#endif

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::SearchCache

int CIdvEffect::SearchCache(const st_string& strFilename)
{
    if (m_pCache)
    {
        int nCount = int(m_pCache->size( ));
        for (int i = 0; i < nCount; ++i)
        {
            if ((*m_pCache)[i].m_strFilename == strFilename)
                return i;
        }
    }

    return -1;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::Release

void CIdvEffect::Release(void)
{
    if (m_pCache)
    {
        int nCacheIndex = SearchCache(m_strFilename);
        if (nCacheIndex < 0)
        {
            IdvInternal("Cannot find shader [%s] in cache to delete", m_strFilename.c_str( ));
        }
        else
        {
            // if this is the last use of this cached shader, delete the shader
            if (--(*m_pCache)[nCacheIndex].m_nRefCount == 0)
            {
#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
                IdvSafeRelease(m_pDxEffect);
#endif
#ifdef SPEEDTREE_OPENGL
                if (m_pCgEffect)
                {
                    cgDestroyEffect(m_pCgEffect);
                    m_pCgEffect = NULL;
                }
#endif
                // then remove the cache entry from the cache vector
                (void) m_pCache->erase(m_pCache->begin( ) + nCacheIndex);
                if (m_pCache->empty( ))
                {
                    st_delete<st_vector_shadercache>(m_pCache, "CIdvEffect::st_vector_shadercache");
                    m_pCache = NULL;
                }
            }
        }
    }

#ifdef SPEEDTREE_OPENGL
    // delete Cg context if this is the last effect freed
    if (m_pContext)
        --m_nContextRefCount;

    if (m_nContextRefCount == 0 && m_pContext)
    {
        cgDestroyContext(m_pContext);
        m_pContext = NULL;
    }
    else if (m_nContextRefCount < 0)
    {
        IdvWarning("CIdvEffect::Release() called with no effect allocated\n");
    }
#endif
}


#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)
#if defined(SPEEDTREE_FX_LITE) && defined(_XBOX)

///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::LoadShaderFxLite

st_string CIdvEffect::LoadShaderFxLite(const st_string& strFilename, const st_vector_string& vShaderDefines)
{
    st_string strError;

    if (IdvFileExists(strFilename))
    {
        // shader debugging stuff
        LPD3DXBUFFER pBuffer = NULL;
        DWORD dwShaderFlags = 0;
#ifdef DEBUG_VS
        dwShaderFlags |= D3DXSHADER_DEBUG | D3DXSHADER_SKIPOPTIMIZATION;
#endif

        // setup shader #defines
        st_assert((vShaderDefines.size( ) % 2) == 0); // must be an even number of strings
        D3DXMACRO* pShaderMacros = st_new_array<D3DXMACRO>(vShaderDefines.size( ) / 2 + 1, "CIdvEffect::Load");
        int i = 0;
        for ( ; i < int(vShaderDefines.size( )); i += 2)
        {
            pShaderMacros[i / 2].Name = vShaderDefines[i].c_str( );
            pShaderMacros[i / 2].Definition = vShaderDefines[i + 1].c_str( );
        }

        // terminate the shader array
        pShaderMacros[++i / 2].Name = NULL;
        pShaderMacros[i / 2].Definition = NULL;

        LPD3DXBUFFER pEffectData;
        if (FAILED(FXLCompileEffectFromFileExA(strFilename.c_str( ), pShaderMacros, NULL, dwShaderFlags, &pEffectData, &pBuffer, NULL)))
        {
            if (pBuffer)
            {
                LPVOID pCompileErrors = pBuffer->GetBufferPointer( );
                strError = (const char*) pCompileErrors;
            }
            IdvSafeRelease(m_pDxEffect);
        }
        else
        {
            if (FAILED(FXLCreateEffect(m_pDx, pEffectData->GetBufferPointer( ), NULL, &m_pDxEffect)))
            {
                strError = "Couldn't compile effect";
                IdvSafeRelease(m_pDxEffect);
            }
            pEffectData->Release( );
        }

        st_delete_array<D3DXMACRO>(pShaderMacros, "CIdvEffect::Load");
    }
    else
        strError = IdvFormatString("Shader file [%s] does not exist", strFilename.c_str( ));

    return strError;
}

#else

///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::LoadShaderDirectX

st_string CIdvEffect::LoadShaderDirectX(const st_string& strFilename, const st_vector_string& vShaderDefines)
{
    st_string strError;

    if (IdvFileExists(strFilename))
    {
        // shader debugging stuff
        LPD3DXBUFFER pBuffer = NULL;
        DWORD dwShaderFlags = 0;
#ifdef DEBUG_VS
        dwShaderFlags |= D3DXSHADER_DEBUG | D3DXSHADER_SKIPOPTIMIZATION;
#endif

        // setup shader #defines
        st_assert((vShaderDefines.size( ) % 2) == 0); // must be an even number of strings
        D3DXMACRO* pShaderMacros = st_new_array<D3DXMACRO>(vShaderDefines.size( ) / 2 + 1, "CIdvEffect::D3DXMACRO[]");
        int i = 0;
        for ( ; i < int(vShaderDefines.size( )); i += 2)
        {
            pShaderMacros[i / 2].Name = vShaderDefines[i].c_str( );
            pShaderMacros[i / 2].Definition = vShaderDefines[i + 1].c_str( );
        }
        // terminate the shader array
        pShaderMacros[i / 2].Name = NULL;
        pShaderMacros[i / 2].Definition = NULL;

#ifdef WIN32
        char szCurrentDir[_MAX_PATH];
        _getcwd(szCurrentDir, _MAX_PATH);

        // attempt to load the CgFX file
        _chdir(IdvPath(strFilename).c_str( ));
#endif

#ifdef _XBOX
        if (FAILED(D3DXCreateEffectFromFileA(m_pDx, m_strFilename.c_str( ), pShaderMacros, NULL, dwShaderFlags, NULL, &m_pDxEffect, &pBuffer)))
#else
        if (FAILED(D3DXCreateEffectFromFileA(m_pDx, IdvNoPath(m_strFilename).c_str( ), pShaderMacros, NULL, dwShaderFlags, NULL, &m_pDxEffect, &pBuffer)))
#endif
        {
            if (pBuffer)
            {
                LPVOID pCompileErrors = pBuffer->GetBufferPointer( );
                strError = (const char*) pCompileErrors;
            }
            IdvSafeRelease(m_pDxEffect);
        }
        st_delete_array<D3DXMACRO>(pShaderMacros, "CIdvEffect::D3DXMACRO[]");

#ifdef WIN32
        // restore the previous working dir
        _chdir(szCurrentDir);
#endif
    }
    else
        strError = IdvFormatString("Shader file [%s] does not exist", strFilename.c_str( ));

    return strError;
}

#endif
#endif


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::LoadShaderOpenGL

#ifdef SPEEDTREE_OPENGL
st_string CIdvEffect::LoadShaderOpenGL(const st_string& strFilename, const st_vector_string& vShaderDefines)
{
    st_string strError;

    if (IdvFileExists(strFilename))
    {
        ++m_nContextRefCount;
        if (!m_pContext)
        {
            m_pContext = cgCreateContext( );
            if (!m_pContext)
                IdvError("Failed to create Cg context - cannot load shader files");
        }

        if (m_pContext)
        {
            cgGLSetManageTextureParameters(m_pContext, CG_TRUE);

#ifdef PS3
            strError = CreatePS3Effect( );
#else
            cgGLRegisterStates(m_pContext);
            cgGLSetOptimalOptions(cgGLGetLatestProfile(CG_GL_VERTEX));
            cgGLSetOptimalOptions(cgGLGetLatestProfile(CG_GL_FRAGMENT));
            cgGLSetDebugMode(CG_FALSE);

#ifdef SPEEDTREE_CG_DEFERRED_CONSTANTS
            cgSetParameterSettingMode(m_pContext, CG_DEFERRED_PARAMETER_SETTING);
#else
            cgSetParameterSettingMode(m_pContext, CG_IMMEDIATE_PARAMETER_SETTING );
#endif

            // setup shader #defines
            st_assert((vShaderDefines.size( ) % 2) == 0); // must be an even number of strings
            st_vector_string vShaderMacros;
            int i = 0;
            for (i = 0; i < int(vShaderDefines.size( )); i += 2)
                vShaderMacros.push_back(IdvFormatString("-D%s=%s", vShaderDefines[i].c_str( ), vShaderDefines[i + 1].c_str( )).c_str( ));

            // add SPEEDTREE_OPENGL
            vShaderMacros.push_back("-DSPEEDTREE_OPENGL");

            // allocate and fill an array of char*
            const char** pShaderMacros = st_new_array<const char*>(vShaderMacros.size( ) + 1, "CIdvEffect::const char*[]");
            for (i = 0; i < int(vShaderMacros.size( )); ++i)
                pShaderMacros[i] = vShaderMacros[i].c_str( );
            pShaderMacros[i] = NULL;

            // cgCreateEffectFromFile doesn't seem to want to find include files that aren't in the current working directory even
            // though cgc.exe will find them OK.  We've put a hack here to push the current working directory, change to the shader's
            // directory & compile, then switch back.
#ifdef WIN32
            char szCurrentDir[_MAX_PATH];
            (void) _getcwd(szCurrentDir, _MAX_PATH);

            // attempt to load the CgFX file
            (void) _chdir(IdvPath(strFilename).c_str( ));
            //m_strFilename = IdvNoPath(m_strFilename);
#endif
            m_pCgEffect = cgCreateEffectFromFile(m_pContext, IdvNoPath(m_strFilename).c_str( ), (const char**) pShaderMacros);

            if (!m_pCgEffect)
            {
                const char* pListing = cgGetLastListing(m_pContext);
                if (pListing)
                    strError = pListing;
                else
                    strError = "Unknown error";
            }
#ifdef WIN32
            // restore the previous working dir
            (void) _chdir(szCurrentDir);
#endif

            // delete the shader macros
            st_delete_array<const char*>(pShaderMacros, "CIdvEffect::const char*[]");
#endif // PS3
        }
    }
    else
        strError = IdvFormatString("Shader file [%s] does not exist", strFilename.c_str( ));

    return strError;
}

#endif


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::CreatePS3Effect

#ifdef PS3
st_string CIdvEffect::CreatePS3Effect(void)
{
    st_string strError;

    if (m_pContext)
    {
        cgGLRegisterStates(m_pContext);
        m_pCgEffect = cgCreateEffect(m_pContext, "ignored", NULL);
    }
    else
        strError = "Cg context not found";

    return strError;
}
#endif


///////////////////////////////////////////////////////////////////////  
//  CIdvEffect::PrintCgContextPrograms

#ifdef SPEEDTREE_OPENGL

void CIdvEffect::PrintCgContextPrograms(void)
{
    CGprogram xProgram = cgGetFirstProgram(m_pContext);
    while (xProgram)
    {
        IdvReport("  Shader: [%15s], Profile: [%s]\n", 
            cgGetProgramString(xProgram, CG_PROGRAM_ENTRY),
            cgGetProgramString(xProgram, CG_PROGRAM_PROFILE));

        xProgram = cgGetNextProgram(xProgram);
    }
}
#endif // SPEEDTREE_OPENGL

#endif // !SPEEDTREE_LOAD_BINARY_SHADERS

