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

#include "SpeedTreeTimeTracker.h"

#ifdef SPEEDTREE_TRACK_TIME
#ifdef WIN32
#pragma warning (disable : 4702)
#endif
using namespace std;


///////////////////////////////////////////////////////////////////////
//  Static member variables

st_string CSpeedTreeTimeTracker::m_strPrefix;
int CSpeedTreeTimeTracker::m_nMaxPrefixLength = 0;
CSpeedTreeTimeTracker::st_map_timers* CSpeedTreeTimeTracker::m_pActiveTimers = NULL;
CSpeedTreeTimeTracker::st_vector_timerdesc* CSpeedTreeTimeTracker::m_pResults = NULL;

typedef CSpeedTreeTimeTracker::st_map_timers::iterator TimerMapIter;


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::SetPrefix

void CSpeedTreeTimeTracker::SetPrefix(const st_string& strPrefix)
{
    m_strPrefix = strPrefix;
    m_nMaxPrefixLength = st_max(m_nMaxPrefixLength, int(strPrefix.length( )));
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::StartTimer

void CSpeedTreeTimeTracker::StartTimer(ECategory eCategory, const st_string& strDescription)
{
    STimerDesc sDesc(eCategory, strDescription);

    // make sure a timer with the same description isn't already active
    if (!m_pActiveTimers)
        AllocateStaticMembers( );

    TimerMapIter iMap = m_pActiveTimers->find(sDesc);

    // if it's not already in the map
    if (iMap == m_pActiveTimers->end( ))
    {
        CIdvTimer* pTimer = new ("CSpeedTreeTimeTracker::CIdvTimer") CIdvTimer;
        (*m_pActiveTimers)[sDesc] = pTimer;
        pTimer->Start( );
    }
    // if it is already in the map
    else
    {
        IdvWarning("CSpeedTreeTimeTracker::StartTimer, Timer already active: [%s]", strDescription.c_str( ));
    }
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::StopTimer

void CSpeedTreeTimeTracker::StopTimer(ECategory eCategory, const st_string& strDescription)
{
    if (m_pActiveTimers)
    {
        STimerDesc sDesc(eCategory, strDescription);

        // make sure a timer with the same description isn't already active
        TimerMapIter iMap = m_pActiveTimers->find(sDesc);

        // it should already be in the map
        if (iMap != m_pActiveTimers->end( ))
        {
            // stop the timer
            iMap->second->Stop( );

            // add the result
            if (!m_pResults)
                AllocateStaticMembers( );

            m_pResults->push_back(iMap->first);
            m_pResults->back( ).m_dTime = iMap->second->GetMilliSec( );
            m_pResults->back( ).m_strPrefix = m_strPrefix;
            st_delete<CIdvTimer>(iMap->second, "CSpeedTreeTimeTracker::CIdvTimer");
            m_pActiveTimers->erase(iMap);
        }
        // if not, we need to report it
        else
        {
            IdvWarning("CSpeedTreeTimeTracker::StopTimer, Timer not active: [%s]", strDescription.c_str( ));
        }
    }
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::Report

st_string CSpeedTreeTimeTracker::Report(bool bReportSeparateTimers, const char* pOutputFilename, bool bFlushRecord)
{
    st_string strOutput;

    if (m_pResults && m_pActiveTimers)
    {
        // sum up the timers for each category and store the separate timers by category
        double adAggregates[NUM_CATEGORIES] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
        st_vector_timerdesc vSortedTimers[NUM_CATEGORIES];
        for (int i = 0; i < int(m_pResults->size( )); ++i)
        {
            adAggregates[m_pResults->at(i).m_eCategory] += m_pResults->at(i).m_dTime;
            vSortedTimers[m_pResults->at(i).m_eCategory].push_back(m_pResults->at(i));
        }

        // sort each category so that we can report the timers from longest to shortest
        for (int j = 0; j < NUM_CATEGORIES; ++j)
            sort(vSortedTimers[j].begin( ), vSortedTimers[j].end( ));

        // report the measurements
        st_string vstrCategoryNames[NUM_CATEGORIES] = 
        {
            "Total initialization time",
            "Total texture loading time",
            "Total shader loading time",
            "Total SPT loading and computing time",
            "Total remaining/misc. tasks"
        };

        // use the longest prefix value given to specify the output formatting
        st_string strFormat = IdvFormatString("    [%%6.1f ms, %%4.1f%%%%] %%%ds - %%s\n", m_nMaxPrefixLength);

        strOutput += IdvFormatString("  [%6.1f ms] Total initialization time\n", adAggregates[TOTAL]);
        for (int j = TOTAL + 1; j < NUM_CATEGORIES; ++j)
        {
            strOutput += IdvFormatString("  [%6.1f ms, %4.1f%%] %s\n", adAggregates[j], 100.0 * adAggregates[j] / adAggregates[TOTAL], vstrCategoryNames[j].c_str( ));

            if (bReportSeparateTimers)
            {
                for (int k = 0; k < int(vSortedTimers[j].size( )); ++k)
                {
                    strOutput += IdvFormatString(strFormat.c_str( ),
                        vSortedTimers[j][k].m_dTime, 100.0 * vSortedTimers[j][k].m_dTime / adAggregates[j],
                        vSortedTimers[j][k].m_strPrefix.c_str( ),
                        vSortedTimers[j][k].m_strDescription.c_str( ));
                }
            }
        }

        // write the results to a file (useful for console development)
        if (pOutputFilename)
        {
            FILE* pFile = fopen(pOutputFilename, "w");
            if (pFile)
            {
                fprintf(pFile, "%s", strOutput.c_str( ));
                fclose(pFile);
            }
            else
                IdvWarning("Failed to open output timer file [%s]", pOutputFilename);
        }

        // delete the static memory used to hold the measurements
        if (bFlushRecord)
        {
            // delete any active timers
            for (TimerMapIter iMap = m_pActiveTimers->begin( ); iMap != m_pActiveTimers->end( ); ++iMap)
                st_delete<CIdvTimer>(iMap->second, "CSpeedTreeTimeTracker::CIdvTimer");
            m_pActiveTimers->clear( );

            // flush the results
            m_pResults->clear( );
        }
    }

    return strOutput;
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::FreeMemory

void CSpeedTreeTimeTracker::FreeMemory(void)
{
    if (m_pActiveTimers && !m_pActiveTimers->empty( ))
    {
        IdvWarning("CSpeedTreeTimeTracker::FreeMemory: Some timers are still active:");
        int i = 1;
        for (TimerMapIter iMap = m_pActiveTimers->begin( ); iMap != m_pActiveTimers->end( ); ++iMap)
        {
            IdvWarning("\t%d) %s", i++, iMap->first.m_strDescription.c_str( ));
        }
    }

    st_delete<st_map_timers>(m_pActiveTimers, "CSpeedTreeTimeTracker::st_map_timers");
    st_delete<st_vector_timerdesc>(m_pResults, "CSpeedTreeTimeTracker::st_vector_timerdesc");
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::ResultsContainDescription

bool CSpeedTreeTimeTracker::ResultsContainDescription(const st_string& strKey)
{
    int nCount = int(m_pResults->size( ));
    for (int i = 0; i < nCount; ++i)
        if (m_pResults->at(i).m_strDescription == strKey)
            return true;

    return false;
}


///////////////////////////////////////////////////////////////////////
//  CSpeedTreeTimeTracker::AllocateStaticMembers

void CSpeedTreeTimeTracker::AllocateStaticMembers(void)
{
    if (!m_pActiveTimers)
        m_pActiveTimers = new ("CSpeedTreeTimeTracker::st_map_timers") st_map_timers;
    if (!m_pResults)
        m_pResults = new ("CSpeedTreeTimeTracker::st_vector_timerdesc") st_vector_timerdesc;
}


#endif // SPEEDTREE_TRACK_TIME
