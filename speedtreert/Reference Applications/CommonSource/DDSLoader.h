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
#include "SpeedTreeMemory.h"
#include <map>


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define map<st_string, unsigned int>
DefineAllocator(st_allocator_cellmap);
typedef std::map<st_string, unsigned int, std::less<st_string>, st_allocator_cellmap<std::pair<st_string, unsigned int> > > st_map_ddsfiles;


///////////////////////////////////////////////////////////////////////  
//  class CDDSLoader

class CDDSLoader
{
public:

static  unsigned int        LoadFromFile(const st_string& strFilename, bool bReport = false);
static  unsigned int        LoadFromData(unsigned char* pchData, int iNumBytes, bool bReport = false);
static  void                ClearCache(bool bDeleteTextures = false);

private:
static  st_map_ddsfiles     m_mapCache;
};

