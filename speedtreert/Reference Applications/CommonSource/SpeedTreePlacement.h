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


///////////////////////////////////////////////////////////////////////  
//  struct SSpeedTreeType
//
//  SSpeedTreeType is used to refer to a single SPT model as it pertains to
//  describing a forest (e.g. PopulateFromStfFile() and PopulateRandomly()
//  expect them in population descriptions).  This lightweight struct
//  should not be confused with CSpeedTreeWrapper, which contains most
//  of the code necessary to load, render, and manage a model defined
//  in an SPT file.
//
//  SSpeedTreeInstance (below) is used to place instances of SPT models which
//  is why SSpeedTreeType has no position, scale, rotation, etc.

struct SSpeedTreeType // known as "base trees" in the CSpeedTreeForest class
{
    SSpeedTreeType( ) :
        m_nSeed(1),
        m_fSize(-1.0f),
        m_fSizeVariance(0.0f),
        m_nUniqueId(-1)
    {
    }

    st_string   m_strSptFilename;   // relative path where SPT was loaded from
    int         m_nSeed;            // seed value; 1 = use the seed in the SPT file
    float       m_fSize;            // basic size of the tree; -1.0 = use the size in the SPT file
    float       m_fSizeVariance;    // allowable variance; 0.0 = no variance
    int         m_nUniqueId;        // a unique identifier, used to distinguish SPT files of the same name;
                                    // must be assigned a unique value
};


///////////////////////////////////////////////////////////////////////  
//  struct SSpeedTreeInstance
//
//  SSpeedTreeInstance is used to refer to a single instance of an tree
//  model.  While SSpeedTreeType is used to describe an SPT model, this
//  struct is used to describe an instance of that model placed in a
//  forest.  This lightweight struct should not be confused with 
//  CSpeedTreeInstance (class not struct) which contains more information
//  needed to efficiently render an instance.

struct SSpeedTreeInstance
{
    SSpeedTreeInstance( ) :
        m_nBaseIndex(-1),
        m_fScale(1.0f),
        m_fRotation(0.0f)
    {
        m_afPos[0] = m_afPos[1] = m_afPos[2] = 0.0f;
    }

    int         m_nBaseIndex;   // zero-based index into SPT (SSpeedTreeType) model vector
    float       m_afPos[3];     // (x,y,z) position in world coords
    float       m_fScale;       // scale of tree (1.0 == default scale)
    float       m_fRotation;    // tree rotation in radians
};


///////////////////////////////////////////////////////////////////////  
//  SpeedTree memory management
//
//  Used to capture heap allocations in STL containers to report back to
//  SpeedTreeRT's allocation mechanism

// define vector<SSpeedTreeType>
DefineAllocator(st_allocator_vector_treetype);
typedef std::vector<SSpeedTreeType, st_allocator_vector_treetype<SSpeedTreeType> > st_vector_treetype;

// define vector<SSpeedTreeInstance>
DefineAllocator(st_allocator_vector_treeinstance);
typedef std::vector<SSpeedTreeInstance, st_allocator_vector_treetype<SSpeedTreeInstance> > st_vector_treeinstance;

// define vector<vector<SSpeedTreeInstance>>
DefineAllocator(st_allocator_vector_vector_treeinstance);
typedef std::vector<st_vector_treeinstance, st_allocator_vector_treetype<st_vector_treeinstance> > st_vector_vector_treeinstance;


///////////////////////////////////////////////////////////////////////  
//  class CSpeedTreeStfParser declaration
//
//  This class is used to parse an STF file (the format is described in the SpeedTree 
//  documentation).  It makes the data available as a vector of tree types (the SPT 
//  files it loaded), and a vector<vector>> of instances.  The two dimensions of the 
//  instances data structure are:
//
//      instance_vector_vector[type_type_index][instance #]
//
//  Example code printing the positions of all tree instances:
//
//      for (int nType = 0; nType < GetTreeTypes( ).size( ); ++nType)
//      {
//          for (int nInstance = 0; nInstance < GetTreeInstances( )[nType].size( ); ++nInstance)
//          {
//              const float* pPos = GetTreeInstance[nType][nInstance].m_afPos;
//              printf("tree[%d][%d] pos = (%g, %g, %g)\n", nType, nInstance, pPos[0], pPos[1], pPos[2]);
//          }
//      }

class CSpeedTreeStfParser
{
public:
        bool                                    Parse(const char* pFilename);
        const st_vector_treetype&               GetTreeTypes(void) const     { return m_vBaseTrees; }
        const st_vector_vector_treeinstance&    GetTreeInstances(void) const { return m_vInstances; }

private:
        st_vector_treetype                      m_vBaseTrees;
        st_vector_vector_treeinstance           m_vInstances;
};

