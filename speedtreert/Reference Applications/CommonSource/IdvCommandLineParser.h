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
#include "SpeedTreeForestManager.h"


///////////////////////////////////////////////////////////////////////  
//  class CIdvCommandLineParser declaration

class CIdvCommandLineParser
{
public:
                    CIdvCommandLineParser( );
virtual             ~CIdvCommandLineParser( );

        bool        Parse(int argc, char* argv[], CSpeedTreeForestManager::SConfig& sConfig);

private:
        void        ParseForestDirs(const char* pDirs, CSpeedTreeForestManager::SConfig& sConfig);
};

