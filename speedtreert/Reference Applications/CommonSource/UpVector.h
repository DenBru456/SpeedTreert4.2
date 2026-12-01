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


///////////////////////////////////////////////////////////////////////  
//  Assign3d

#ifdef SPEEDTREE_UPVECTOR_Y
inline void Assign3d(float afDest[3], const float afSource[3])
{
    afDest[0] = -afSource[0];
    afDest[1] = afSource[2];
    afDest[2] = afSource[1];
}
inline void Assign3d(float afDest[3], float x, float y, float z)
{
    afDest[0] = -x;
    afDest[1] = z;
    afDest[2] = y;
}
inline const float* Convert3d(const float afSource[3])
{
    static float afConvert[3];

    afConvert[0] = -afSource[0];
    afConvert[1] = afSource[2];
    afConvert[2] = afSource[1];

    return afConvert;
}
inline const float* Convert3d(float x, float y, float z)
{
    static float afConvert[3];

    afConvert[0] = -x;
    afConvert[1] = z;
    afConvert[2] = y;

    return afConvert;
}
inline idv::Vec3 Convert3d(const idv::Vec3& vSource)
{
    return idv::Vec3(-vSource[0], vSource[2], vSource[1]);
}

#else // POS_Z

inline void Assign3d(float afDest[3], const float afSource[3])
{
    afDest[0] = afSource[0];
    afDest[1] = afSource[1];
    afDest[2] = afSource[2];
}
inline void Assign3d(float afDest[3], float x, float y, float z)
{
    afDest[0] = x;
    afDest[1] = y;
    afDest[2] = z;
}
inline const float* Convert3d(const float afSource[3])
{
    static float afConvert[3];

    afConvert[0] = afSource[0];
    afConvert[1] = afSource[1];
    afConvert[2] = afSource[2];

    return afConvert;
}
inline const float* Convert3d(float x, float y, float z)
{
    static float afConvert[3];

    afConvert[0] = x;
    afConvert[1] = y;
    afConvert[2] = z;

    return afConvert;
}
inline idv::Vec3 Convert3d(const idv::Vec3& vSource)
{
    return vSource;
}

#endif

