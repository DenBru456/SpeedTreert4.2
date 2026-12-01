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

#include "IdvCommandLineParser.h"
#include "IdvFilename.h"
#include "UpVector.h"


///////////////////////////////////////////////////////////////////////  
//  CIdvCommandLineParser::CIdvCommandLineParser

CIdvCommandLineParser::CIdvCommandLineParser( )
{

}


///////////////////////////////////////////////////////////////////////  
//  CIdvCommandLineParser::~CIdvCommandLineParser

CIdvCommandLineParser::~CIdvCommandLineParser( )
{
}


///////////////////////////////////////////////////////////////////////  
//  PrintUsage

void PrintUsage(const char* pExeName)
{
    IdvReport("\tSpeedTreeRT v4.2 Reference Application (c) 2002-2008\n");
    IdvReport("\nUsage:\n\n%s {<options>}\n\n", IdvNoPath(pExeName).c_str( ));
    IdvReport("where options can be (all units are same as SPT files):\n\n");
    IdvReport("\t-forest <SPT dir #1;SPT dir #2;...> list of folders containing SPT files\n");
    IdvReport("\t-area <width> <length>              size of randomly populated area\n");
    IdvReport("\t-fog <start> <end>                  linear fog start and end values\n");
    IdvReport("\t-bgcolor <r> <g> <b>                color of the background/fog in RGB\n");
    IdvReport("\t-lightdir <x> <y> <z>               direction of light (values will be normalized)\n");
    IdvReport("\t-lightscale <scale>                 scale the lighting range to help normalize the scene\n");
    IdvReport("\t-lightcolor <r> <g> <b>             light color in RGB\n");
    IdvReport("\t-lod <near> <far>                   distance values where LOD begins and end\n");
    IdvReport("\t-random <min> <max>                 range of random scale values for trees\n");
    IdvReport("\t-repeat <value>                     texture repeat value for ground\n");
    IdvReport("\t-numtrees <count>                   total number of trees to place in area\n");
    IdvReport("\t-res <width> <height>               window resolution\n");
    IdvReport("\t-visibility <distance>              distance from camera to horizon\n");
    IdvReport("\t-windowed                           makes the application run in a window\n");
    IdvReport("\t-overlap                            renders all forests simultaneously\n");
    IdvReport("\t-shaders <folder>                   location of .fx files\n");
    IdvReport("\t-verbose                            print detailed information load forest load\n");
    IdvReport(" \n");

    // fog will be disabled if not specified
}


///////////////////////////////////////////////////////////////////////  
//  CIdvCommandLineParser::Parse

bool CIdvCommandLineParser::Parse(int argc, char* argv[], CSpeedTreeForestManager::SConfig& sConfig)
{
    bool bSuccess = false;

    // extract exe path
    sConfig.m_strExePath = IdvPath(argv[0]);

    // scan the options
    bool bForestPathSpecified = false;
    for (int i = 1; i < argc; ++i)
    {
        st_string strCommand = argv[i];
        if (strCommand == "-forest" ||
            strCommand == "-f")
        {
            if (i + 1 < argc)
            {
                ParseForestDirs(argv[++i], sConfig);
                bForestPathSpecified = true;
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-area")
        {
            if (i + 2 < argc)
            {
                sConfig.m_fAreaWidth = float(atof(argv[++i]));
                sConfig.m_fAreaHeight = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-random")
        {
            if (i + 2 < argc)
            {
                sConfig.m_fRandomScaleMin = float(atof(argv[++i]));
                sConfig.m_fRandomScaleMax = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-fog")
        {
            if (i + 2 < argc)
            {
                sConfig.m_fFogStart = float(atof(argv[++i]));
                sConfig.m_fFogEnd = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-bgcolor")
        {
            if (i + 3 < argc)
            {
                sConfig.m_afFogColor[0] = float(atof(argv[++i]));
                sConfig.m_afFogColor[1] = float(atof(argv[++i]));
                sConfig.m_afFogColor[2] = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-lightcolor")
        {
            if (i + 3 < argc)
            {
                sConfig.m_afLightColor[0] = float(atof(argv[++i]));
                sConfig.m_afLightColor[1] = float(atof(argv[++i]));
                sConfig.m_afLightColor[2] = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-lightdir")
        {
            if (i + 3 < argc)
            {
                float x = float(atof(argv[++i]));
                float y = float(atof(argv[++i]));
                float z = float(atof(argv[++i]));
                Assign3d(sConfig.m_afLightDir, x, y, z);
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-lightscale")
        {
            if (i + 1 < argc)
            {
                sConfig.m_fLightScale = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-repeat")
        {
            if (i + 1 < argc)
            {
                sConfig.m_fGroundRepeat = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-lod")
        {
            if (i + 2 < argc)
            {
                sConfig.m_fNearLod = float(atof(argv[++i]));
                sConfig.m_fFarLod = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-fov")
        {
            if (i + 1 < argc)
            {
                sConfig.m_fFieldOfView = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-numtrees")
        {
            if (i + 1 < argc)
            {
                sConfig.m_nNumTrees = atoi(argv[++i]);
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-res")
        {
            if (i + 2 < argc)
            {
                sConfig.m_nWindowWidth = atoi(argv[++i]);
                sConfig.m_nWindowHeight = atoi(argv[++i]);
                sConfig.m_bForcedResolution = true;
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-visibility")
        {
            if (i + 1 < argc)
            {
                sConfig.m_fVisibility = float(atof(argv[++i]));
            }
            else
                PrintUsage(argv[0]);
        }
        else if (strCommand == "-windowed" ||
                 strCommand == "-window")
        {
            sConfig.m_bFullscreen = false;
        }
        else if (strCommand == "-fullscreen")
        {
            sConfig.m_bFullscreen = true;
        }
        else if (strCommand == "-overlap" ||
                 strCommand == "-simul")
        {
            sConfig.m_bOverlappingForests = true;
        }
        else if (strCommand == "-verbose")
        {
            sConfig.m_bVerbosePrint = true;
        }
        else if (strCommand == "-shader" ||
                 strCommand == "-shaders")
        {
            if (i + 1 < argc)
            {
                sConfig.m_strShaderPath = st_string(argv[++i]);
            }
            else
                PrintUsage(argv[0]);
        }
        else
        {
            IdvWarning("Unknown command [%s]\n", strCommand.c_str( ));
            PrintUsage(argv[0]);
        }
    }
    bSuccess = true;

    if (!bForestPathSpecified && !sConfig.m_strExePath.empty( ))
    {
#ifndef PS3
        sConfig.m_vForestFiles[0] = sConfig.m_strExePath + sConfig.m_vForestFiles[0];
        IdvReport("Defaulting forest to [%s]\n", sConfig.m_vForestFiles[0].c_str( ));
#endif
    }

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  CIdvCommandLineParser::ParseForestDirs
//
//  Input parameter is a set of folders, separated by semicolons

void CIdvCommandLineParser::ParseForestDirs(const char* pForestDirs, CSpeedTreeForestManager::SConfig& sConfig)
{
    st_string strForestDirs(pForestDirs);

    if (!strForestDirs.empty( ))
    {
        sConfig.m_vForestFiles.clear( );
        bool bLastOne = false;
        st_string::size_type uiScanStart = 0;
        while (!bLastOne)
        {
            st_string::size_type uiSemiColonPos = strForestDirs.find(";", uiScanStart);

            st_string strOneForest = strForestDirs.substr(uiScanStart, uiSemiColonPos - uiScanStart);
            if (!strOneForest.empty( ))
            {
                sConfig.m_vForestFiles.push_back(strOneForest);
            }

            if (uiSemiColonPos >= strForestDirs.length( ))
                bLastOne = true;
            
            uiScanStart = uiSemiColonPos + 1;
        }
    }
}


