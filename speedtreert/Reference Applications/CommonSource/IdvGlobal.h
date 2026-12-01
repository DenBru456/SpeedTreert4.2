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
#include <stdio.h>
#include <cstdlib>
#include <cstdarg>
#include "SpeedTreeMemory.h"
#if defined(WIN32) && !defined(_XBOX)
#include <windows.h>
#endif
#ifdef PS3
#include <errno.h>
#endif
#include "IdvVectorMath.h"


////////////////////////////////////////////////////////////
// st_min & st_max
//
// Some platforms use max and min, others use st_max and st_min - we're using
// our own definitions

#define st_max(a,b)  (((a) > (b)) ? (a) : (b))
#define st_min(a,b)  (((a) < (b)) ? (a) : (b))


////////////////////////////////////////////////////////////
// IdvInterpolate

template <class T> inline T IdvInterpolate(const T& tStart, const T& tEnd, float fPercent)
{
    return static_cast<T>((tStart + (tEnd - tStart) * fPercent));
}


///////////////////////////////////////////////////////////////////////  
//  IdvFileExists

inline bool IdvFileExists(const st_string& strFilename)
{
    FILE* pFile = fopen(strFilename.c_str( ), "r");
    bool bExists = (pFile != NULL);
    if (pFile)
        fclose(pFile);

    return bExists;
}


///////////////////////////////////////////////////////////////////////  
//  INTERNAL_FORMAT_STRING macro
//  This code is used in the next few functions. Can't use a function call
//  because of the variable arguments.

#if !defined(PS3) && !defined(vsnprintf)
#define vsnprintf _vsnprintf
#endif

#define INTERNAL_FORMAT_STRING \
    st_string strValue; \
    if (pField != NULL) \
    { \
        size_t uiLength = strlen(pField); \
        if (uiLength > 0) \
        { \
            st_vector_char vCharBuffer(uiLength * 2); \
            va_list vlArgs; \
            va_start(vlArgs, pField); \
            int iCharsWritten = vsnprintf(&(vCharBuffer[0]), vCharBuffer.size( ) - 1, pField, vlArgs); \
            while (iCharsWritten == -1 || iCharsWritten > (int)vCharBuffer.size( ) - 2) \
            { \
                vCharBuffer.resize(st_max(iCharsWritten + 2, (int)vCharBuffer.size( ) * 2)); \
                iCharsWritten = vsnprintf(&(vCharBuffer[0]), vCharBuffer.size( ) - 1, pField, vlArgs); \
            } \
            va_end(vlArgs); \
            if (iCharsWritten != -1 && iCharsWritten <= (int)vCharBuffer.size( )) \
                strValue = &(vCharBuffer[0]); \
        } \
    } \


///////////////////////////////////////////////////////////////////////  
//  IdvFormatString

inline st_string IdvFormatString(const char* pField, ...)
{
    INTERNAL_FORMAT_STRING;

    return strValue;
}


////////////////////////////////////////////////////////////
// IdvError

inline void IdvError(const char* pField, ...)
{
    INTERNAL_FORMAT_STRING;

#if defined(WIN32) && !defined(_XBOX)
    (void) MessageBoxA(NULL, strValue.c_str( ), "SpeedTree ERROR", MB_ICONERROR | MB_OK);
#else
    fprintf(stderr, "\nSpeedTree ERROR: %s\n", strValue.c_str( ));
#endif
}


////////////////////////////////////////////////////////////
// IdvWarning

inline void IdvWarning(const char* pField, ...)
{
    INTERNAL_FORMAT_STRING;

    // display the warning
    fprintf(stderr, "SpeedTree WARNING: %s\n", strValue.c_str( ));
}


////////////////////////////////////////////////////////////
// IdvInternal

inline void IdvInternal(const char* pField, ...)
{
    INTERNAL_FORMAT_STRING;

    // display the fatal error
#if defined(WIN32) && !defined(_XBOX)
    (void) MessageBoxA(NULL, strValue.c_str( ), "SpeedTree INTERNAL ERROR", MB_ICONERROR | MB_OK);
#else
    fprintf(stderr, "SpeedTree INTERNAL ERROR: %s\n", strValue.c_str( ));
#endif
}


////////////////////////////////////////////////////////////
// IdvReport

inline void IdvReport(const char* pField, ...)
{
    INTERNAL_FORMAT_STRING;

    // display the report
    printf("%s", strValue.c_str( ));
}


/////////////////////////////////////////////////////////////////////////////
//  IdvColorToUInt

inline unsigned int IdvColorToUInt(float fR, float fG, float fB, float fA = 1.0f)
{
    unsigned int uiRed = (unsigned int) (fR * 255.0f);
    unsigned int uiGreen = (unsigned int) (fG * 255.0f);
    unsigned int uiBlue = (unsigned int) (fB * 255.0f);
    unsigned int uiAlpha = (unsigned int) (fA * 255.0f);

    return ((uiRed << 0) + (uiGreen << 8) + (uiBlue << 16) + (uiAlpha << 24));
}


/////////////////////////////////////////////////////////////////////////////
//  IdvColorToUInt

inline unsigned int IdvColorToUInt(const float afColor[4])
{
    return IdvColorToUInt(afColor[0], afColor[1], afColor[2], afColor[3]);
}


/////////////////////////////////////////////////////////////////////////////
//  IdvColorToFloats

inline void IdvColorToFloats(unsigned int uiColor, float afColor[4])
{
    afColor[0] = ((uiColor & 0x000000FF) >> 0) / 255.0f;
    afColor[1] = ((uiColor & 0x0000FF00) >> 8) / 255.0f;
    afColor[2] = ((uiColor & 0x00FF0000) >> 16) / 255.0f;
    afColor[3] = ((uiColor & 0xFF000000) >> 24) / 255.0f;
}


////////////////////////////////////////////////////////////
// IdvClamp

template <class T> inline T IdvClamp(T tValue, T tMinValue, T tMaxValue)
{
    T tReturn = st_min(tValue, tMaxValue);
    return st_max(tReturn, tMinValue);
}


////////////////////////////////////////////////////////////
// class CSpeedTreeResource

class CSpeedTreeResource
{
public:
        // priority of < 0 inserts the path at the front of the list,
        // a priority of >= 0 appends it to the list
static  void                AddSearchPath(const st_string& strPath, int nPriority = 1); 
static  st_string           FindFile(const st_string& strFilename); // returns fullpath location
static  void                FreeResources(void);

private:
static  st_vector_string*   m_pSearchPaths;
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<idv::Vec3>
DefineAllocator(st_allocator_vector_vec3);
typedef std::vector<idv::Vec3, st_allocator_vector_vec3<idv::Vec3> > st_vector_vec3;


////////////////////////////////////////////////////////////
// st_assert

#ifdef _DEBUG
    // assertion macro
    #define st_assert(a) \
        if (!(a))        \
        {                \
            IdvInternal("Assertion failed\nLine %d, file: %s\n", __LINE__, __FILE__); \
            abort( ); \
        }
#else
    //  If in release mode, st_assert is defined as a no op.
    #define st_assert(x)
#endif


////////////////////////////////////////////////////////////
// UNREFERENCED_PARAMETER

#ifdef PS3
#define st_unreferenced_parameter(x) (x) = (x)
#else
#define st_unreferenced_parameter(x) (x)
#endif
