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

#ifdef SPEEDTREE_TRACK_TIME

#include "IdvGlobal.h"
#include "IdvTimer.h"
#include "stl_vector.h"


///////////////////////////////////////////////////////////////////////  
//  class CSpeedTreeTimeTracker declaration

class CSpeedTreeTimeTracker
{
public:
        enum ECategory
        {
            TOTAL, TEXTURE, SHADER, LOAD_AND_COMPUTE, OTHER, NUM_CATEGORIES
        };

        struct STimerDesc
        {
            STimerDesc(ECategory eCategory, const st_string& strDescription) :
                m_eCategory(eCategory),
                m_strDescription(strDescription),
                m_dTime(0.0)
            {
            }

            bool operator<(const STimerDesc& cRight) const
            {
                if (m_dTime == cRight.m_dTime)
                {
                    if (m_eCategory == cRight.m_eCategory)
                    {
                        return (m_strDescription < cRight.m_strDescription);
                    }
                    else
                        return (m_eCategory < cRight.m_eCategory);
                }
                else
                    return (m_dTime > cRight.m_dTime);
            }

            ECategory   m_eCategory;
            st_string   m_strPrefix;
            st_string   m_strDescription;
            double      m_dTime;
        };


        ///////////////////////////////////////////////////////////////////////  
        //  SpeedTree memory management
        //
        //  Used to capture heap allocations in STL containers to report back to
        //  SpeedTreeRT's allocation mechanism

        // define vector<STimerDesc>
        DefineAllocator(st_allocator_timerdesc);
        typedef std::vector<STimerDesc, st_allocator_timerdesc<STimerDesc> > st_vector_timerdesc;

        // define map<STimerDesc, CIdvTimer*>
        DefineAllocator(st_allocator_timermap);
        typedef std::map<STimerDesc, CIdvTimer*, std::less<STimerDesc>, st_allocator_timermap<std::pair<STimerDesc, CIdvTimer*> > > st_map_timers;


static  void                    SetPrefix(const st_string& strPrefix);
static  void                    StartTimer(ECategory eCategory, const st_string& strDescription);
static  void                    StopTimer(ECategory eCategory, const st_string& strDescription);

static  st_string               Report(bool bReportSeparateTimers = false, const char* pOutputFilename = NULL, bool bFlushRecord = true);
static  void                    FreeMemory(void);

private:
static  bool                    ResultsContainDescription(const st_string& strKey);
static  void                    AllocateStaticMembers(void);

static  st_string               m_strPrefix;
static  int                     m_nMaxPrefixLength;
static  st_map_timers*          m_pActiveTimers;
static  st_vector_timerdesc*    m_pResults;
};

#endif // SPEEDTREE_TRACK_TIME
