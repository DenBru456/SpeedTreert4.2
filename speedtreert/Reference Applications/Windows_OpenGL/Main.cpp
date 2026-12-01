///////////////////////////////////////////////////////////////////////  
//
//	*** INTERACTIVE DATA VISUALIZATION (IDV) CONFIDENTIAL AND PROPRIETARY INFORMATION ***
//
//	This software is supplied under the terms of a license agreement or
//	nondisclosure agreement with Interactive Data Visualization, Inc. and
//  may not be copied, disclosed, or exploited except in accordance with 
//  the terms of that agreement.
//
//      Copyright (c) 2003-2008 IDV, Inc.
//      All rights reserved in all media.
//
//		IDV, Inc.
//		Web: http://www.idvinc.com


///////////////////////////////////////////////////////////////////////  
//  Preprocessor

#include "BuildConfig.h"
#include "IdvCommandLineParser.h"
#include "glut.h"
#include "SpeedTreeForestManager.h"
#include "IdvMouseNavigation.h"
#include "IdvAutoCamera.h"
#include "UpVector.h"
#include "ReferenceAllocator.h"
#include "IdvRandom.h"
#include "SpeedTreeTimeTracker.h"
#include "wglew.h"
#include "IdvTimer.h"
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
#include "LocalWindDemo.h"
#endif

using namespace std;


///////////////////////////////////////////////////////////////////////  
//  Prototypes

        int     				main(int argc, char** argv);
static	bool    				InitWindow(void);
static	void    				Display(void);
static	void    				Idle(void);
static	void    				Visible(int nVisible);
static	void    				KeyDown(unsigned char chKey, int nX, int nY);
static	void    				KeyUp(unsigned char chKey, int nX, int nY);
static	void    				SpecialDown(int nKey, int nX, int nY);
static	void    				MouseClick(int nButton, int nState, int nX, int nY);
static	void    				MouseMotion(int nX, int nY);
static	void    				Reshape(int nWidth, int nHeight);
static	void					ReportFrameRate(void);
static	void    				ExitApp(void);


///////////////////////////////////////////////////////////////////////  
//  Variables

// forest management
static	CSpeedTreeForestManager* g_pForestManager = NULL;
static	CSpeedTreeForestManager::SConfig*	g_pForestConfig = NULL;
static  unsigned long        	g_ulRenderBitVector = CSpeedTreeForest::ALL;
static	bool					g_bDrawOverlay = false;

// window
static  int                 	g_nWindow = 0;
static  float               	g_fAspectRatio = 4.0f / 3.0f;
static	float					g_fFieldOfView = 40.0f;
static  float               	g_fNearClipPlane = 1.0f;
                        
// wind         
static	float					g_fCurrentTime = 0.0f;
static  float               	g_fTimeSinceLastFrame = 0.0f; 
static	float					g_fLastFrameTime = 0.0f;
static	CIdvTimer				g_cTimer;

// navigation
static  CMouseNavigation		g_cMouseNavigation;
static  CAutoCamera				g_cAutoCamera;
static	CNavigationBase*		g_pCurrentNavigation = &g_cMouseNavigation;
static	HWND					g_hWnd = NULL;
static	bool					g_bIgnoreNextMouseMove = false;

// memory management
#ifdef SPEEDTREE_USE_CUSTOM_ALLOCATOR
static	CReferenceAllocator		g_cReferenceAllocator;
#endif
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
static	CLocalWindShotManager*	g_pLocalWindShotManager = NULL;
static	bool					g_bCharging = false;
static	float					g_fChargeStartTime = 0.0f;
#endif


///////////////////////////////////////////////////////////////////////  
//  main

int main(int argc, char* argv[])
{
#ifdef SPEEDTREE_USE_CUSTOM_ALLOCATOR
	CSpeedTreeRT::SetAllocator(&g_cReferenceAllocator);
#endif

	// parse argc and argv into CSpeedTreeForestManager::SConfig struct which holds the
	// forest preferences and settings
	CIdvCommandLineParser cCmdLine;
	g_pForestConfig	= new ("CSpeedTreeForestManager::SConfig") CSpeedTreeForestManager::SConfig;
	if (!cCmdLine.Parse(argc, argv, *g_pForestConfig))
		IdvWarning("Command-line option malformed or not set - using default values to fill in the gaps\n");

	// the forest manager can manage N CSpeedTreeForest objects and can switch between them,
	// or render them simultaneously; it can also create multiple forests to handle the
	// rendering of a forest that uses split composite maps
	g_pForestManager = new ("CSpeedTreeForestManager") CSpeedTreeForestManager;

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	g_pLocalWindShotManager = new ("WinMain::CLocalWindShotManager") CLocalWindShotManager;
#endif

	glutInit(&argc, argv);
	glutInitDisplayString("rgb double depth>=24");

	std::string strWindowTitle;
	if (g_pForestConfig->m_bFullscreen && g_pForestConfig->m_bForcedResolution)
	{
		strWindowTitle = "GLUT";
		// full screen with specific resolution
		glutGameModeString(IdvFormatString("%dx%d:32@60", g_pForestConfig->m_nWindowWidth, g_pForestConfig->m_nWindowHeight).c_str( ));
		g_nWindow = glutEnterGameMode( );
	}
	else
	{
#ifdef SPEEDTREE_UPVECTOR_Y
	#ifdef SPEEDTREE_LEFT_HANDED_COORDS
		strWindowTitle = "SpeedTreeRT v4.2 Reference App (OpenGL), +Y Up Axis, LHCS";
	#else
		strWindowTitle = "SpeedTreeRT v4.2 Reference App (OpenGL), +Y Up Axis, RHCS";
	#endif
#else
	#ifdef SPEEDTREE_LEFT_HANDED_COORDS
		strWindowTitle = "SpeedTreeRT v4.2 Reference App (OpenGL), +Z Up Axis, LHCS";
	#else
		strWindowTitle = "SpeedTreeRT v4.2 Reference App (OpenGL), +Z Up Axis, RHCS";
	#endif
#endif

		// windowed
		glutInitWindowSize(g_pForestConfig->m_nWindowWidth, g_pForestConfig->m_nWindowHeight);
		g_nWindow = glutCreateWindow(strWindowTitle.c_str( ));

		// fullscreen with no resolution
		if (g_pForestConfig->m_bFullscreen)
			glutFullScreen( );
	}	

	if (InitWindow( ))
	{
		g_hWnd = FindWindow("GLUT", strWindowTitle.c_str( ));
		glutMainLoop( );
	}

    return 0;
}


///////////////////////////////////////////////////////////////////////  
//  InitWindow

bool InitWindow(void)
{
    bool bSuccess = false;

    // initialize OpenGL extensions (for DDS files, compression, etc)
	GLenum err = glewInit( );
	if (err != GLEW_OK)
	{
		IdvError("GLEW initialization failed: %s\n", glewGetErrorString(err));
		exit(-1);
	}

    // glut setup
	if (wglSwapIntervalEXT)
		wglSwapIntervalEXT(0);
	glutDisplayFunc(Display);
    glutVisibilityFunc(Visible);
	glutKeyboardFunc(KeyDown);
	glutKeyboardUpFunc(KeyUp);
	glutSpecialFunc(SpecialDown);
	glutMouseFunc(MouseClick);
    glutMotionFunc(MouseMotion);
    glutReshapeFunc(Reshape);

    // OpenGL setup
    glClearColor(g_pForestConfig->m_afFogColor[0], g_pForestConfig->m_afFogColor[1], g_pForestConfig->m_afFogColor[2], 1.0f);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_ALPHA_TEST);

	// set texture orientation for OpenGL
	CSpeedTreeRT::SetTextureFlip(false);

#ifdef SPEEDTREE_TRACK_TIME
	CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::TOTAL, "Reference application initialization");
#endif

	CSpeedTreeForest::PrintVersion( );
	if (g_pForestConfig->m_bVerbosePrint)
	{
		IdvReport("   OpenGL Version: %s\n", glGetString(GL_VERSION));
		IdvReport("  OpenGL Renderer: %s\n", glGetString(GL_RENDERER));
		IdvReport("     glew Version: %s\n", glewGetString(GLEW_VERSION));
		IdvReport("\n");
	}

	g_pForestManager->SetConfig(*g_pForestConfig);
	if (g_pForestManager->LoadForests(g_pForestConfig->m_vForestFiles))
	{
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
		st_vector_forestp vForests;
		int nNumForests = g_pForestManager->ActiveForests(vForests);
		st_vector_string vSourceFilenames;
		g_pLocalWindShotManager->GetSpeedWindProfiles(vSourceFilenames);
		for (int i = 0; i < nNumForests; ++i)
			vForests[i]->PreCacheLocalSpeedWindProfiles(vSourceFilenames);
#endif

		CSpeedTreeForest::PrintKeys( );
		CSpeedTreeForest::PrintMouseControls( );
		g_pForestManager->PrintConfig( );
		g_pForestManager->PrintSpeedTreeModels(g_pForestConfig->m_bVerbosePrint);
		if (g_pForestConfig->m_bVerbosePrint)
		{
			IdvReport("\n** Cg Shaders Loaded **\n\n");
			CIdvEffect::PrintCgContextPrograms( );
		}

		// setup the camera
		idv::Region cForestExtents;
		idv::Vec3 cStartingPos;
		float fNavigationScalar = 1.0f;
		g_pForestManager->GetCameraInfo(cForestExtents, cStartingPos, fNavigationScalar);
		g_cAutoCamera.SetExtents(cForestExtents);
		g_pCurrentNavigation->SetCameraPos(cStartingPos);
		g_pCurrentNavigation->SetSpeedScales(fNavigationScalar);

		g_pForestManager->SetProjection(g_fAspectRatio, g_pForestConfig->m_nWindowWidth, g_pForestConfig->m_nWindowHeight);

		bSuccess = true;
	}
	else
	{
		IdvError("SpeedTree FATAL ERROR - Unable to continue\n");
		exit(-1);
	}

#ifdef SPEEDTREE_TRACK_TIME
	CSpeedTreeTimeTracker::StopTimer(CSpeedTreeTimeTracker::TOTAL, "Reference application initialization");
	if (g_pForestConfig->m_bVerbosePrint)
	{
		IdvReport("\n** Loading Performance **\n\n");
		IdvReport("%s\n", CSpeedTreeTimeTracker::Report(true).c_str( ));
	}
	CSpeedTreeTimeTracker::FreeMemory( );
#endif

	g_cTimer.Start( );

    return bSuccess;
}


///////////////////////////////////////////////////////////////////////  
//  Display

void Display(void)
{
	st_assert(g_pForestManager);
	st_assert(g_pForestConfig);

	// clear the viewport
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
	// setup the projection 
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity( );
    gluPerspective(g_fFieldOfView, g_fAspectRatio, g_fNearClipPlane, g_pForestConfig->m_fVisibility);

#ifdef SPEEDTREE_LEFT_HANDED_COORDS
	glScalef(1.0f, 1.0f, -1.0f);
#endif

	// query the projection back to pass into the forest camera
	float afProjection[16];
	glGetFloatv(GL_PROJECTION_MATRIX, afProjection);

	// position the camera
    const float* pCameraMatrix = g_pCurrentNavigation->GetCameraTransform( );

	g_pForestManager->UpdateCamera(g_pCurrentNavigation->GetCameraPos( ), afProjection, pCameraMatrix);
	g_pForestManager->Draw(g_ulRenderBitVector);

    glutSwapBuffers( );
}


///////////////////////////////////////////////////////////////////////  
//  Idle

void Idle(void)
{
	st_assert(g_pForestManager);
	st_assert(g_pForestConfig);

	// have to put these here because shift and control presses don't count as events in GLUT
	g_pCurrentNavigation->SetShiftKeyState(GetKeyState(VK_SHIFT) < 0);
	g_pCurrentNavigation->SetControlKeyState(GetKeyState(VK_CONTROL) < 0);

	// track global and per-frame time
	g_cTimer.Stop( );
	g_fCurrentTime = g_cTimer.GetSec( );
	g_fTimeSinceLastFrame = g_fCurrentTime - g_fLastFrameTime;
	g_fLastFrameTime = g_fCurrentTime;

	// query the currently active forests
	st_vector_forestp vForests;
	int nNumForests = g_pForestManager->ActiveForests(vForests);
	st_assert(!vForests.empty( ));

	// advance navigation
	bool bSwitchCandidate = g_pCurrentNavigation->Advance(g_fTimeSinceLastFrame, vForests[(int) g_fCurrentTime % (int) vForests.size( )]);

	if (bSwitchCandidate)
		g_pForestManager->SetActiveGroupIndex(int(IdvRandom(0, 10000)) % g_pForestManager->GetNumForestGroups( ));

	ReportFrameRate( );

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	// advance local wind shots
	g_pLocalWindShotManager->Advance(g_fCurrentTime);
	st_vector_windsource vLocalWindSources;
	g_pLocalWindShotManager->GetSpeedTreeWindSources(vLocalWindSources);

	// advance wind sources
	for (int nForest = 0; nForest < nNumForests; ++nForest)
		vForests[nForest]->SetLocalWindSources(vLocalWindSources);
#else
	st_unreferenced_parameter(nNumForests);
#endif

	// advance time & wind
	g_pForestManager->Advance(g_fCurrentTime);

	// check and report OpenGL errors
	GLenum eError = glGetError( );
	if (eError != GL_NO_ERROR)
		fprintf(stderr, "<error> OpenGL error [%s]\n", gluErrorString(eError));
	while (eError != GL_NO_ERROR)
		eError = glGetError( );

	if (g_nWindow)
		glutPostWindowRedisplay(g_nWindow);
}


///////////////////////////////////////////////////////////////////////  
//  Visible

void Visible(int nVisible)
{
    if (nVisible == GLUT_VISIBLE)
        glutIdleFunc(Idle);
    else
        glutIdleFunc(NULL);
}


///////////////////////////////////////////////////////////////////////  
//  KeyDown

void KeyDown(unsigned char chKey, int , int )
{
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	static bool bCharging = false;
	static float fChargeStartTime = 0.0f;
#endif

	if (chKey >= '1' && chKey <= '9')
	{
		int nIndex = int(chKey - '1');
		if (nIndex < g_pForestManager->GetNumForestGroups( ))
		{
			if (g_pForestConfig->m_bOverlappingForests)
				g_pForestManager->ToggleVisibility(nIndex);
			else
				g_pForestManager->SetActiveGroupIndex(nIndex);
		}
	}
	else
	{
		switch (chKey)
		{
		case 27: // quit
			ExitApp( );
			break;
		case '[':
			{
				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
				{
					vActiveForests[nForest]->SpinTrees(-0.05f);
					vActiveForests[nForest]->ForceCameraUpdate( );
				}
			}
			break;
		case ']':
			{
				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
				{
					vActiveForests[nForest]->SpinTrees(0.05f);
					vActiveForests[nForest]->ForceCameraUpdate( );
				}
			}
			break;
		case 'b': case 'B': // toggle branches
			g_ulRenderBitVector ^= CSpeedTreeForest::BRANCHES;
			break;
		case 'l': case 'L': // toggle leaves
			g_ulRenderBitVector ^= CSpeedTreeForest::LEAVES;
			break;
		case 'f': case 'F': // toggle fronds
			g_ulRenderBitVector ^= CSpeedTreeForest::FRONDS;
			break;
		case 'z': case 'Z': // toggle billboards
			g_ulRenderBitVector ^= CSpeedTreeForest::BILLBOARDS;
			break;
#ifdef SPEEDTREE_EXTRAS
		case 'g': case 'G': // toggle ground
			g_pForestManager->GroundToggle( );
			break;
#endif
		case 't': case 'T': // toggle alpha testing
			{
				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
					vActiveForests[nForest]->ToggleAlphaTesting( );
			}
			break;
		case 'i': case 'I': // toggle wireframe
			{
				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
					vActiveForests[nForest]->ToggleWireframe( );
			}
			break;
		case 'n': case 'N': // toggle normal mapping
			{
				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
					vActiveForests[nForest]->ToggleNormalMapping( );
			}
			break;
#ifdef SPEEDTREE_EXTRAS
		case 'o': case 'O': // toggle overlay
			g_pForestManager->OverlayToggle( );
			g_bDrawOverlay = !g_bDrawOverlay;
			break;
		case ',': case '<': // zoom into overlay
			{
				if (g_bDrawOverlay)
					g_pForestManager->OverlayZoom(-1.05f);
			}
			break;
		case '.': case '>': // zoom into overlay
			{
				if (g_bDrawOverlay)
					g_pForestManager->OverlayZoom(1.05f);
			}
			break;
#endif
		case 'x': case 'X': // rotate light
			{
				idv::Vec3 cLightDir(Convert3d(cosf(2.0f * g_fCurrentTime), sinf(2.0f * g_fCurrentTime), 1.0f));
				cLightDir.Normalize( );

				st_vector_forestp vActiveForests;
				int nNumForests = g_pForestManager->ActiveForests(vActiveForests);
				for (int nForest = 0; nForest < nNumForests; ++nForest)
					vActiveForests[nForest]->SetLighting(cLightDir, g_pForestConfig->m_afLightColor, g_pForestConfig->m_fLightScale);
			}
			break;
		case 'c': case 'C': // toggle demo camera
			if (g_pCurrentNavigation == &g_cMouseNavigation)
				g_pCurrentNavigation = &g_cAutoCamera;
			else
				g_pCurrentNavigation = &g_cMouseNavigation;
			break;
		case 'w': case 'W':
			g_pCurrentNavigation->MoveForward( );
			break;
		case 'a': case 'A':
			g_pCurrentNavigation->MoveLeft( );
			break;
		case 's': case 'S':
			g_pCurrentNavigation->MoveBackward( );
			break;
		case 'd': case 'D':
			g_pCurrentNavigation->MoveRight( );
			break;
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
		case ' ': // charge up a local wind source
			if (!g_bCharging)
			{
				g_fChargeStartTime = g_fCurrentTime;
				g_bCharging = true;
			}
			break;
#endif
		}
	}
}


///////////////////////////////////////////////////////////////////////  
//  KeyUp

void KeyUp(unsigned char chKey, int , int )
{
	switch (chKey)
	{
	case 'w': case 'W':
		g_pCurrentNavigation->MoveForward(false);
		break;
	case 'a': case 'A':
		g_pCurrentNavigation->MoveLeft(false);
		break;
	case 's': case 'S':
		g_pCurrentNavigation->MoveBackward(false);
		break;
	case 'd': case 'D':
		g_pCurrentNavigation->MoveRight(false);
		break;
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	case ' ': // charge up a local wind source
		const float* pCameraPos = g_pCurrentNavigation->GetCameraPos( );
		const float* pCameraTrans = g_pCurrentNavigation->GetCameraTransform( );

		g_pLocalWindShotManager->ShootNext(g_fCurrentTime - g_fChargeStartTime,
			idv::Vec3(-pCameraTrans[2], -pCameraTrans[6], -pCameraTrans[10]),
			idv::Vec3(pCameraPos[0], pCameraPos[1], pCameraPos[2]));

		g_bCharging = false;
		break;
#endif
	}
}


///////////////////////////////////////////////////////////////////////  
//  SpecialDown

void SpecialDown(int nKey, int , int )
{
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	switch (nKey)
	{
		case  GLUT_KEY_UP: // up arrow
			g_pLocalWindShotManager->CycleNextShotUp( );
			break;
		case  GLUT_KEY_DOWN: // down arrow
			g_pLocalWindShotManager->CycleNextShotDown( );
			break;
	}
#else
	st_unreferenced_parameter(nKey);
#endif
}


///////////////////////////////////////////////////////////////////////  
//  MouseClick

void MouseClick(int nButton, int nState, int nX, int nY)
{
	CMouseNavigation::EMouseButton eNavButton = CMouseNavigation::BUTTON_NONE;
	if (nButton == 0)
		eNavButton = CMouseNavigation::BUTTON_LEFT;
	else if (nButton == 1)
		eNavButton = CMouseNavigation::BUTTON_MIDDLE;
	else if (nButton == 2)
		eNavButton = CMouseNavigation::BUTTON_RIGHT;

	// shift/ctrl to speed or slow
	int nModifiers = glutGetModifiers( );
	g_pCurrentNavigation->SetShiftKeyState((nModifiers & GLUT_ACTIVE_SHIFT) != 0);
	g_pCurrentNavigation->SetControlKeyState((nModifiers & GLUT_ACTIVE_CTRL) != 0);

	// handle mouse centering and cursor hiding
	if (eNavButton == CMouseNavigation::BUTTON_MIDDLE || eNavButton == CMouseNavigation::BUTTON_RIGHT)
	{
		if (nState)
		{
			ShowCursor(TRUE);
		}
		else
		{
			g_bIgnoreNextMouseMove = true;
			ShowCursor(FALSE);
		}
	}

	g_pCurrentNavigation->MouseButton(eNavButton, !nState, nX, nY);
}


///////////////////////////////////////////////////////////////////////  
//  MouseMotion

void MouseMotion(int nX, int nY)
{
    // g_pCurrentNavigation->MouseMotion(nX, nY);

	if (g_pCurrentNavigation->IsButtonDown(CNavigationBase::BUTTON_LEFT))
	{
		if (nX > 3000)
			nX = nX - 65535;
		if (nY > 3000)
			nY = nY - 65535;
		g_pCurrentNavigation->MouseMotion(nX, nY);
	}
	else if(g_pCurrentNavigation->IsButtonDown(CNavigationBase::BUTTON_MIDDLE) ||
		    g_pCurrentNavigation->IsButtonDown(CNavigationBase::BUTTON_RIGHT))
	{
		POINT ptCursor;
		GetCursorPos(&ptCursor);
		RECT rectWindow;
		GetWindowRect(g_hWnd, &rectWindow);
		POINT ptCenter;
		ptCenter.x = (rectWindow.left + rectWindow.right) / 2;
		ptCenter.y = (rectWindow.bottom + rectWindow.top) / 2;

		if (!g_bIgnoreNextMouseMove)
			g_pCurrentNavigation->MouseMotion(ptCursor.x - ptCenter.x, ptCursor.y - ptCenter.y);

		if (ptCursor.x != ptCenter.x || ptCursor.y != ptCenter.y)
		{
			SetCursorPos(ptCenter.x, ptCenter.y);
			g_bIgnoreNextMouseMove = false;
		}
	}
}


///////////////////////////////////////////////////////////////////////  
//  Reshape

void Reshape(int nWindowWidth, int nWindowHeight)
{
    glViewport(0, 0, nWindowWidth, nWindowHeight);
    g_fAspectRatio = nWindowWidth / static_cast<float>(nWindowHeight);

	g_pForestManager->SetProjection(g_fAspectRatio, nWindowWidth, nWindowHeight);
}


///////////////////////////////////////////////////////////////////////  
//  ReportFrameRate

void ReportFrameRate(void)
{
	const float c_fReportInterval = 0.75f;
	static float fLastReportTime = g_fCurrentTime;
	static int nFrameCount = 0;

	++nFrameCount;
	float fTimeSinceLastReport = g_fCurrentTime - fLastReportTime;

	if (fTimeSinceLastReport >= c_fReportInterval)
	{
		// query active forests
		st_vector_forestp vForests;
		int nNumForests = g_pForestManager->ActiveForests(vForests);

		CSpeedTreeForest::SDrawStats sSum;
		for (int i = 0; i < nNumForests; ++i)
		{
			const CSpeedTreeForest::SDrawStats& sStats = vForests[i]->GetDrawStats( );

			sSum.m_nNumTrianglesDrawn += sStats.m_nNumTrianglesDrawn;
			sSum.m_nNumDrawCalls += sStats.m_nNumDrawCalls;
			sSum.m_nNum3DTrees += sStats.m_nNum3DTrees;
			sSum.m_nNumBBs += sStats.m_nNumBBs;
			sSum.m_nBufferBinds += sStats.m_nBufferBinds;
#ifdef SPEEDTREE_LOCAL_WIND_EFFECTS
			sSum.m_nNumLocallyComputedTrees += sStats.m_nNumLocallyComputedTrees;
			sSum.m_fLocalComputeTime += sStats.m_fLocalComputeTime;
#endif
		}

		float fFrameRate = nFrameCount / fTimeSinceLastReport;
		IdvReport("%.1f fps, %.1f ms, %.1f Ktris, %.2f Mtris/sec, %d draw calls, %d 3D trees, %d BBs, binds: %d", 
			fFrameRate, 
			1000.0f / fFrameRate, 
			sSum.m_nNumTrianglesDrawn / 1000.0f,
			sSum.m_nNumTrianglesDrawn * fFrameRate / 1000000.0f,
			sSum.m_nNumDrawCalls,
			sSum.m_nNum3DTrees,
			sSum.m_nNumBBs,
			sSum.m_nBufferBinds);

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
		IdvReport(", %.1f ms local compute\n",	sSum.m_fLocalComputeTime);
#else
		IdvReport("\n");
#endif

		fLastReportTime = g_fCurrentTime;
		nFrameCount = 0;
	}
}


///////////////////////////////////////////////////////////////////////  
//  ExitApp

void ExitApp(void)
{
	try
	{
		glutDestroyWindow(g_nWindow);

		// delete forest manager object and configuration
		st_delete<CSpeedTreeForestManager>(g_pForestManager, "CSpeedTreeForestManager");
		st_delete<CSpeedTreeForestManager::SConfig>(g_pForestConfig, "CSpeedTreeForestManager::SConfig");
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
		st_delete<CLocalWindShotManager>(g_pLocalWindShotManager, "WinMain::CLocalWindShotManager");
#endif

#ifdef SPEEDTREE_MEMORY_STATS
		CSpeedTreeAllocator::Report("st_memory_report_windows_opengl.csv", true);
#endif
		exit(0);
	}

	catch (...)
	{
		IdvError("Unknown exception thrown when deleting CSpeedTreeForestManager object");
	}
}

