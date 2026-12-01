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
#ifdef SPEEDTREE_DIRECTX9
#include <d3d9.h>
#include <d3dx9.h>
#include <dxerr.h>
#endif
#ifdef _XBOX
#include <xtl.h>
#include <xgraphics.h>
#include <dxerr9.h>
#endif
#include <cassert>
#include <cstdio>

//#define SPEEDTREE_IGNORE_DX9_ERRORS


#if defined(SPEEDTREE_DIRECTX9) || defined(_XBOX)


///////////////////////////////////////////////////////////////////////  
//  IdvWideToAnsi

inline const char* IdvWideToAnsi(const WCHAR* pWideString)
{
    st_assert(pWideString);

    static char szDestination[1024];
    (void) WideCharToMultiByte(CP_ACP, 0, pWideString, -1, szDestination, 1023 * sizeof(char), NULL, NULL);

    return szDestination;
}


///////////////////////////////////////////////////////////////////////  
//  Dx9Verify

inline void Dx9Verify(HRESULT hResult)
{
#ifdef SPEEDTREE_IGNORE_DX9_ERRORS
#else
    if (FAILED(hResult))
    {
        IdvWarning("DirectX 9.0 call failed in file %s, line %d\n", __FILE__, __LINE__);

#ifdef SPEEDTREE_DIRECTX9
        const char* pError = DXGetErrorStringA(hResult);
#endif
#ifdef _XBOX
        const char* pError = DXGetErrorString9(hResult);
#endif
        IdvWarning("DirectX 9.0 error code: [%s]\n", pError);
    }

#ifdef _DEBUG
    st_assert(!FAILED(hResult));
#endif
#endif
}


///////////////////////////////////////////////////////////////////////  
//  IdvSafeRelease (macro)

#define IdvSafeRelease(p)      { if (p) { (p)->Release(); (p) = NULL; } }


#endif // SPEEDTREE_DIRECTX9 | _XBOX

