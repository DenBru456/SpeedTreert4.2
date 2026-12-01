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

#include "SpeedTreePlacement.h"
#include "SpeedTreeTimeTracker.h"
#include "UpVector.h"
#include "IdvFilename.h"
using namespace std;


///////////////////////////////////////////////////////////////////////  
//  CSpeedTreeStfParser::Parse

bool CSpeedTreeStfParser::Parse(const char* pFilename)
{
    bool bSuccess = false;

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::OTHER, "Loading STF file '" + IdvNoPath(pFilename) + "'");
#endif

    // clear internal storage
    m_vBaseTrees.clear( );
    m_vInstances.clear( );

    // open the file
    int nAttemptedReads = 0, nSuccessfulReads = 0;            
    FILE* pFile = fopen(pFilename, "r");
    if (pFile)
    {
        // find the end of the file
        fseek(pFile, 0L, SEEK_END);
        int nEnd = ftell(pFile);
        fseek(pFile, 0L, SEEK_SET);

        int nTree = 0;
        while (ftell(pFile) != nEnd)
        {
            // keep track of the tree for error reporting
            ++nTree;

            // read the mandatory data
            char szName[1024];
            unsigned int nSeed = 0, nNumInstances = 0;
            float fSize = 0.0f, fSizeVariance = 0.0f;
            float afPos[3] = { 0.0f };
            nAttemptedReads++;
            if (fscanf(pFile, "%s %d %g %g %d\n", szName, &nSeed, &fSize, &fSizeVariance, &nNumInstances) == 5)
            {
                nSuccessfulReads++;
                nAttemptedReads += nNumInstances;

                // store the new base tree type
                SSpeedTreeType sBaseTree;
                sBaseTree.m_strSptFilename = IdvPath(pFilename) + st_string(szName);
                sBaseTree.m_nSeed = nSeed;
                sBaseTree.m_fSize = fSize;
                sBaseTree.m_fSizeVariance = fSizeVariance;
                sBaseTree.m_nUniqueId = nTree - 1;
                m_vBaseTrees.push_back(sBaseTree);

                // expand the instance vector by one to store this base tree's instances
                m_vInstances.push_back(st_vector_treeinstance( ));

                // instances
                for (unsigned int i = 0; i < nNumInstances; ++i)
                {
                    // read the instance location
                    float fRotation = 0.0f;
                    float fScale = 1.0f;
                    if (fscanf(pFile, "%g %g %g %g %g\n", afPos, afPos + 1, afPos + 2, &fRotation, &fScale) == 5)
                    {
                        // make an instance of this tree
                        SSpeedTreeInstance sInstance;
                        Assign3d(sInstance.m_afPos, afPos);
                        sInstance.m_fRotation = fRotation;
                        sInstance.m_fScale = fScale;
                        sInstance.m_nBaseIndex = int(m_vBaseTrees.size( )) - 1;
                        m_vInstances.back( ).push_back(sInstance);

                        ++nSuccessfulReads;
                    }
                    else
                        IdvWarning("Error reading STF instance data [tree %d in %s]", nTree, pFilename);
                }
            }
            else
                IdvWarning("Error reading STF base data [tree %d in %s]", nTree, pFilename);
        }
        fclose(pFile);

        bSuccess = !m_vBaseTrees.empty( ) &&
                   !m_vInstances.empty( ) &&
                   nAttemptedReads == nSuccessfulReads &&
                   nAttemptedReads > 0;
    }
    else
        IdvError("Failed to open STF file [%s]: %s", pFilename, strerror(errno));

#ifdef SPEEDTREE_TRACK_TIME
    CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::OTHER, "Loading STF file '" + IdvNoPath(pFilename) + "'");
#endif

    return bSuccess;
}



