///////////////////////////////////////////////////////////////////////  
//
//	*** INTERACTIVE DATA VISUALIZATION (IDV) PROPRIETARY INFORMATION ***
//
//	This software is supplied under the terms of a license agreement or
//	nondisclosure agreement with Interactive Data Visualization and may
//	not be copied or disclosed except in accordance with the terms of
//	that agreement.
//
//      Copyright (c) 2003-2008 IDV, Inc.
//      All Rights Reserved.
//
//		IDV, Inc.
//		Web: http://www.idvinc.com


///////////////////////////////////////////////////////////////////////  
//  Preprocessor

#pragma warning(disable : 4723 4995)
#include "BuildConfig.h"
#include "DXUT/DXUT.h"
#include "IdvCommandLineParser.h"
#include "resource.h"
#include "IdvState.h"
#include "IdvMouseNavigation.h"
#include "IdvAutoCamera.h"
#include "IdvVectorMath.h"
#include "UpVector.h"
#include "ReferenceAllocator.h"
#include "IdvRandom.h"
#include "SpeedTreeTimeTracker.h"
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
#include "LocalWindDemo.h"
#endif
using namespace std;


///////////////////////////////////////////////////////////////////////  
//	Function prototypes

static	bool	CALLBACK	IsDeviceAcceptable(D3DCAPS9* pCaps, D3DFORMAT AdapterFormat, D3DFORMAT BackBufferFormat, bool bWindowed, void* pUserContext);
static	bool    CALLBACK	ModifyDeviceSettings(DXUTDeviceSettings* pDeviceSettings, void* pUserContext);
static	HRESULT CALLBACK	OnCreateDevice(IDirect3DDevice9* pd3dDevice, const D3DSURFACE_DESC* pBackBufferSurfaceDesc, void* pUserContext);
static	HRESULT CALLBACK	OnResetDevice(IDirect3DDevice9* pd3dDevice, const D3DSURFACE_DESC* pBackBufferSurfaceDesc, void* pUserContext);
static	void    CALLBACK	OnFrameMove(double fTime, float fElapsedTime, void* pUserContext);
static	void    CALLBACK	OnFrameRender(IDirect3DDevice9* pd3dDevice, double fTime, float fElapsedTime, void* pUserContext);
static	LRESULT CALLBACK	MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool* pbNoFurtherProcessing, void* pUserContext);
static	void    CALLBACK	KeyboardProc(UINT nChar, bool bKeyDown, bool bAltDown, void* pUserContext);
static	void    CALLBACK	MouseProc(bool bLeftButtonDown, bool bRightButtonDown, bool bMiddleButtonDown, bool bSideButton1Down, bool bSideButton2Down, INT nMouseWheelDelta, INT xPos, INT yPos, void* pUserContext);
static	void    CALLBACK	OnLostDevice(void* pUserContext);
static	void    CALLBACK	OnDestroyDevice(void* pUserContext);
static	void				ReportFrameRate(void);
static  PCHAR*				CommandLineToArgvA(PCHAR CmdLine, int* _argc);


///////////////////////////////////////////////////////////////////////  
//	Global variables

static	CSpeedTreeForestManager*			g_pForestManager = NULL;
static	CSpeedTreeForestManager::SConfig*	g_pForestConfig = NULL;
static	unsigned long						g_ulRenderBitVector = CSpeedTreeForest::ALL;
static	bool								g_bDrawOverlay = false;
static	CMouseNavigation					g_cMouseNavigation;
static	CAutoCamera							g_cAutoCamera;
static	CNavigationBase*					g_pCurrentNavigation = &g_cMouseNavigation;
static	float								g_fNearClipPlane = 2.5f;
static	float								g_fFieldOfView = 40.0f;
static	float								g_fAspectRatio = 4.0f / 3.0f;
static	float								g_fCurrentTime = 0.0f;
static	float								g_fTimeSinceLastFrame = 0.0f;
#ifdef SPEEDTREE_USE_CUSTOM_ALLOCATOR
static	CReferenceAllocator					g_cReferenceAllocator;
#endif
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
static	CLocalWindShotManager*				g_pLocalWindShotManager = NULL;
#endif


///////////////////////////////////////////////////////////////////////  
//  WinMain
//
// Entry point to the program. Initializes everything, and goes into a
// message-processing loop. Idle time is used to render the scene.

INT WINAPI WinMain(HINSTANCE hInst, HINSTANCE hIgnored, LPSTR lpCmdLine, INT)
{
#ifdef SPEEDTREE_USE_CUSTOM_ALLOCATOR
	// all heap allocations by SpeedTreeRT and the main SpeedTree reference application
	// classes will pass through this allocator interface
	CSpeedTreeRT::SetAllocator(&g_cReferenceAllocator);
#endif

	// create console so that prints can be seen
	AllocConsole( );                 // allocate console window
	freopen("CONOUT$", "a", stderr); // redirect stderr to console
	freopen("CONOUT$", "a", stdout); // redirect stdout also
	freopen("CONIN$", "r", stdin);
	SetConsoleTitleA("SpeedTree Console Window");

	// check DirectX version
	#if (D3DX_SDK_VERSION != 36)
		#error The SpeedTreeRT Reference Application expects a different version of the DirectX SDK
		#error Disable this check if you are confident your version of DirectX will work.
	#endif
	if (!D3DXCheckVersion(D3D_SDK_VERSION, D3DX_SDK_VERSION))
		IdvError("This SpeedTreeRT Reference Application was built with a different version of the DirectX SDK than is installed.\n");

	// convert the command-line to standard argc and argv
	int argc = 0;
	char** argv = CommandLineToArgvA(GetCommandLineA( ), &argc);

	// parse argc and argv into CSpeedTreeForestManager::SConfig struct which holds the
	// forest preferences and settings
	CIdvCommandLineParser cCmdLine;
	g_pForestConfig = new ("WinMain::CSpeedTreeForestManager::SConfig") CSpeedTreeForestManager::SConfig;
	if (!cCmdLine.Parse(argc, argv, *g_pForestConfig))
		IdvWarning("Command-line option malformed or not set - using default values to fill in the gaps\n");
	GlobalFree(argv);

	// the forest manager can manage N CSpeedTreeForest objects and can switch between them,
	// or render them simultaneously; it can also create multiple forests to handle the
	// rendering of a forest that uses split composite maps
	g_pForestManager = new ("WinMain::CSpeedTreeForestManager") CSpeedTreeForestManager;

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	g_pLocalWindShotManager = new ("WinMain::CLocalWindShotManager") CLocalWindShotManager;
#endif

	// Set the callback functions. These functions allow the sample framework to notify
	// the application about device changes, user input, and windows messages.  The 
	// callbacks are optional so you need only set callbacks for events you're interested 
	// in. However, if you don't handle the device reset/lost callbacks then the sample 
	// framework won't be able to reset your device since the application must first 
	// release all device resources before resetting.  Likewise, if you don't handle the 
	// device created/destroyed callbacks then the sample framework won't be able to 
	// recreate your device resources.
	DXUTSetCallbackD3D9DeviceCreated(OnCreateDevice);
	DXUTSetCallbackD3D9DeviceReset(OnResetDevice);
	DXUTSetCallbackD3D9DeviceLost(OnLostDevice);
	DXUTSetCallbackD3D9DeviceDestroyed(OnDestroyDevice);
	DXUTSetCallbackMsgProc(MsgProc);
	DXUTSetCallbackKeyboard(KeyboardProc);
	DXUTSetCallbackMouse(MouseProc);
	DXUTSetCallbackD3D9FrameRender(OnFrameRender);
	DXUTSetCallbackFrameMove(OnFrameMove);
	DXUTSetCallbackD3D9DeviceAcceptable(IsDeviceAcceptable);
	DXUTSetCallbackDeviceChanging(ModifyDeviceSettings);

	// show the cursor and clip it when in full screen
	DXUTSetCursorSettings(true, true);

	// Initialize the sample framework and create the desired Win32 window and Direct3D 
	// device for the application. Calling each of these functions is optional, but they
	// allow you to set several options which control the behavior of the framework.
	DXUTInit(false);
	HICON hIcon = LoadIcon(NULL, MAKEINTRESOURCE(IDC_WINDOW));
#ifdef SPEEDTREE_UPVECTOR_Y
	#ifdef SPEEDTREE_LEFT_HANDED_COORDS
		DXUTCreateWindow(L"SpeedTreeRT v4.2 Reference App (DirectX 9.0c), +Y Up Axis, LHCS", NULL, hIcon);
	#else
		DXUTCreateWindow(L"SpeedTreeRT v4.2 Reference App (DirectX 9.0c), +Y Up Axis, RHCS", NULL, hIcon);
	#endif
#else
	#ifdef SPEEDTREE_LEFT_HANDED_COORDS
		DXUTCreateWindow(L"SpeedTreeRT v4.2 Reference App (DirectX 9.0c), +Z Up Axis, LHCS", NULL, hIcon);
	#else
		DXUTCreateWindow(L"SpeedTreeRT v4.2 Reference App (DirectX 9.0c), +Z Up Axis, RHCS", NULL, hIcon);
	#endif
#endif

	int nSuggestedWidth = ((!g_pForestConfig->m_bForcedResolution && g_pForestConfig->m_bFullscreen) ? 0 : g_pForestConfig->m_nWindowWidth);
	int nSuggestedHeight = ((!g_pForestConfig->m_bForcedResolution && g_pForestConfig->m_bFullscreen) ? 0 : g_pForestConfig->m_nWindowHeight);
	DXUTCreateDevice(!g_pForestConfig->m_bFullscreen, nSuggestedWidth, nSuggestedHeight);

	// Pass control to the sample framework for handling the message pump and 
	// dispatching render calls. The sample framework will call your FrameMove 
	// and FrameRender callback when there is idle time between handling window messages.
	DXUTMainLoop( );

	// clean up console
	fclose(stderr);
	fclose(stdout);
	fclose(stdin);
	FreeConsole( );

	// delete forest manager object and configuration
	st_delete<CSpeedTreeForestManager>(g_pForestManager, "WinMain::CSpeedTreeForestManager");
	st_delete<CSpeedTreeForestManager::SConfig>(g_pForestConfig, "WinMain::CSpeedTreeForestManager::SConfig");
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	st_delete<CLocalWindShotManager>(g_pLocalWindShotManager, "WinMain::CLocalWindShotManager");
#endif

#ifdef SPEEDTREE_MEMORY_STATS
	// this will write a log detailing the heap allocations made by the SpeedTreeRT library
	// as well as the major SpeedTree classes in this reference applications; it will also
	// report any memory leaks that have occurred at this point
	CSpeedTreeAllocator::Report("st_memory_report_windows_directx9.csv", true);
#endif

	return DXUTGetExitCode( );
}


///////////////////////////////////////////////////////////////////////  
//  IsDeviceAcceptable
//
// Called during device initialization, this code checks the device for some 
// minimum set of capabilities, and rejects those that don't pass by returning E_FAIL.

bool CALLBACK IsDeviceAcceptable(D3DCAPS9* pCaps, D3DFORMAT AdapterFormat, D3DFORMAT BackBufferFormat, bool bWindowed, void* pUserContext)
{
	// no fallback defined by this app, so reject any device that 
	// doesn't support at least ps1.1
	if (pCaps->PixelShaderVersion < D3DPS_VERSION(1, 1))
		return false;

	// skip backbuffer formats that don't support alpha blending
	IDirect3D9* pD3D = DXUTGetD3D9Object( ); 
	if (FAILED(pD3D->CheckDeviceFormat( pCaps->AdapterOrdinal, pCaps->DeviceType,
	    AdapterFormat, D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING, 
	    D3DRTYPE_TEXTURE, BackBufferFormat)))
		return false;

	return true;
}


///////////////////////////////////////////////////////////////////////  
//  ModifyDeviceSettings
//
// This callback function is called immediately before a device is created to allow the 
// application to modify the device settings. The supplied pDeviceSettings parameter 
// contains the settings that the framework has selected for the new device, and the 
// application can make any desired changes directly to this structure.  Note however that 
// DXUT will not correct invalid device settings so care must be taken 
// to return valid device settings, otherwise IDirect3D9::CreateDevice() will fail.  

bool CALLBACK ModifyDeviceSettings(DXUTDeviceSettings* pDeviceSettings, void* pUserContext)
{
	if (pDeviceSettings->ver == DXUT_D3D9_DEVICE)
    {
		// 32-bit z-buffer not supported by a lot of different cards
		//pDeviceSettings->d3d9.pp.AutoDepthStencilFormat = D3DFMT_D32;

        IDirect3D9* pD3D = DXUTGetD3D9Object( );
        D3DCAPS9 sCaps;
        pD3D->GetDeviceCaps(pDeviceSettings->d3d9.AdapterOrdinal, pDeviceSettings->d3d9.DeviceType, &sCaps);

        // If device doesn't support HW T&L or doesn't support 1.1 vertex shaders in HW 
        // then switch to SWVP.
        if((sCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) == 0 ||
            sCaps.VertexShaderVersion < D3DVS_VERSION(1,1))
        {
            pDeviceSettings->d3d9.BehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
        }

        // Debugging vertex shaders requires either REF or software vertex processing 
        // and debugging pixel shaders requires REF.  
#ifdef DEBUG_VS
        if (pDeviceSettings->d3d9.DeviceType != D3DDEVTYPE_REF)
        {
            pDeviceSettings->d3d9.BehaviorFlags &= ~D3DCREATE_HARDWARE_VERTEXPROCESSING;
            pDeviceSettings->d3d9.BehaviorFlags &= ~D3DCREATE_PUREDEVICE;                            
            pDeviceSettings->d3d9.BehaviorFlags |= D3DCREATE_SOFTWARE_VERTEXPROCESSING;
        }
#endif
#ifdef DEBUG_PS
        pDeviceSettings->d3d9.DeviceType = D3DDEVTYPE_REF;
#endif

#ifdef NVPERFHUD
		for (UINT uiAdapter = 0; uiAdapter < pD3D->GetAdapterCount( ); ++uiAdapter)  
		{ 
			D3DADAPTER_IDENTIFIER9 sIdentifier; 
			HRESULT hResult = pD3D->GetAdapterIdentifier(uiAdapter, 0, &sIdentifier); 
			if (SUCCEEDED(hResult) && strstr(sIdentifier.Description, "PerfHUD") != 0) 
			{
				pDeviceSettings->d3d9.AdapterOrdinal = uiAdapter; 
				pDeviceSettings->d3d9.DeviceType = D3DDEVTYPE_REF; 
				break; 
			} 
		} 
#endif
    }

    // For the first device created if its a REF device, optionally display a warning dialog box
    static bool s_bFirstTime = true;
    if( s_bFirstTime )
    {
        s_bFirstTime = false;
        if ((DXUT_D3D9_DEVICE == pDeviceSettings->ver && pDeviceSettings->d3d9.DeviceType == D3DDEVTYPE_REF) ||
            (DXUT_D3D10_DEVICE == pDeviceSettings->ver && pDeviceSettings->d3d10.DriverType == D3D10_DRIVER_TYPE_REFERENCE))
            IdvWarning("\n\n\t*** Currently using a reference renderer ***\n\n");
    }

    return true;
}


///////////////////////////////////////////////////////////////////////  
//  OnCreateDevice
//
// This callback function will be called immediately after the Direct3D device has been 
// created, which will happen during application initialization and windowed/full screen 
// toggles. This is the best location to create D3DPOOL_MANAGED resources since these 
// resources need to be reloaded whenever the device is destroyed. Resources created  
// here should be released in the OnDestroyDevice callback. 

HRESULT CALLBACK OnCreateDevice(IDirect3DDevice9* pd3dDevice, const D3DSURFACE_DESC* pBackBufferSurfaceDesc, void* pUserContext)
{
	HRESULT hResult = !S_OK;

	static bool bInitialized = false;

	// set the rendering context
	CIdvGeometryBuffer::SetDevice(pd3dDevice);
	CIdvTexture::SetDevice(pd3dDevice);
	CIdvState::SetDevice(pd3dDevice);
	CIdvEffect::SetDevice(pd3dDevice);

	if (!bInitialized)
	{
		// set texture orientation for DirectX
		CSpeedTreeRT::SetTextureFlip(true);

#ifdef SPEEDTREE_TRACK_TIME
		CSpeedTreeTimeTracker::StartTimer(CSpeedTreeTimeTracker::TOTAL, "Reference application initialization");
#endif

		CSpeedTreeForest::PrintVersion( );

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

			// setup the camera
			idv::Region cForestExtents;
			idv::Vec3 cStartingPos;
			float fNavigationScalar = 1.0f;
			g_pForestManager->GetCameraInfo(cForestExtents, cStartingPos, fNavigationScalar);
			g_cAutoCamera.SetExtents(cForestExtents);
			g_pCurrentNavigation->SetCameraPos(cStartingPos);
			g_pCurrentNavigation->SetSpeedScales(fNavigationScalar);

			g_pForestManager->SetProjection(g_fAspectRatio, g_pForestConfig->m_nWindowWidth, g_pForestConfig->m_nWindowHeight);

			hResult = S_OK;
		}
		else
		{
			MessageBoxA(NULL, "FATAL ERROR - Unable to continue", "SpeedTree", MB_ICONERROR | MB_OK);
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
	
		bInitialized = true;
	}

	return hResult;
}


///////////////////////////////////////////////////////////////////////  
//  OnResetDevice
//
// This callback function will be called immediately after the Direct3D device has been 
// reset, which will happen after a lost device scenario. This is the best location to 
// create D3DPOOL_DEFAULT resources since these resources need to be reloaded whenever 
// the device is lost. Resources created here should be released in the OnLostDevice 
// callback. 

HRESULT CALLBACK OnResetDevice(IDirect3DDevice9* pd3dDevice, const D3DSURFACE_DESC* pBackBufferSurfaceDesc, void* pUserContext)
{
	if (g_pForestConfig && g_pForestManager)
	{
		g_pForestConfig->m_nWindowWidth = pBackBufferSurfaceDesc->Width;
		g_pForestConfig->m_nWindowHeight = pBackBufferSurfaceDesc->Height;

		g_fAspectRatio = g_pForestConfig->m_nWindowWidth / static_cast<float>(g_pForestConfig->m_nWindowHeight);
		g_pForestManager->SetProjection(g_fAspectRatio, pBackBufferSurfaceDesc->Width, pBackBufferSurfaceDesc->Height);
		g_pForestManager->OnResetDevice( );
	}

	return S_OK;
}


///////////////////////////////////////////////////////////////////////  
//  OnFrameMove
//
// This callback function will be called once at the beginning of every frame. This is the
// best location for your application to handle updates to the scene, but is not 
// intended to contain actual rendering calls, which should instead be placed in the 
// OnFrameRender callback.  

void CALLBACK OnFrameMove(double fTime, float fElapsedTime, void* pUserContext)
{
    // compute time
    g_fCurrentTime += fElapsedTime;
	g_fTimeSinceLastFrame = fElapsedTime;

	// query the currently active forests
	st_vector_forestp vForests;
	int nNumForests = g_pForestManager->ActiveForests(vForests);

	// advance navigation
	st_assert(!vForests.empty( ));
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
}


///////////////////////////////////////////////////////////////////////  
//  OnFrameRender
//
// This callback function will be called at the end of every frame to perform all the 
// rendering calls for the scene, and it will also be called if the window needs to be 
// repainted. After this function has returned, DXUT will call 
// IDirect3DDevice9::Present to display the contents of the next buffer in the swap chain

void CALLBACK OnFrameRender(IDirect3DDevice9* pd3dDevice, double fTime, float fElapsedTime, void* pUserContext)
{
    // clear the viewport
	pd3dDevice->Clear(0L, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 
		D3DCOLOR_COLORVALUE(g_pForestConfig->m_afFogColor[0], g_pForestConfig->m_afFogColor[1], g_pForestConfig->m_afFogColor[2], 1.0f), 1.0f, 0L);

    // begin the scene
    if (SUCCEEDED(pd3dDevice->BeginScene( )))
    {
        // set up view
        static D3DXMATRIX matProjection;
#ifdef SPEEDTREE_LEFT_HANDED_COORDS
		D3DXMatrixPerspectiveFovLH(&matProjection, D3DXToRadian(g_fFieldOfView), FLOAT(g_pForestConfig->m_nWindowWidth) / FLOAT(g_pForestConfig->m_nWindowHeight), g_fNearClipPlane, g_pForestConfig->m_fVisibility);
#else
		D3DXMatrixPerspectiveFovRH(&matProjection, D3DXToRadian(g_fFieldOfView), FLOAT(g_pForestConfig->m_nWindowWidth) / FLOAT(g_pForestConfig->m_nWindowHeight), g_fNearClipPlane, g_pForestConfig->m_fVisibility);
#endif

		pd3dDevice->SetTransform(D3DTS_PROJECTION, &matProjection);
		const D3DXMATRIX* pModelview = (D3DXMATRIX*) g_pCurrentNavigation->GetCameraTransform( );
        pd3dDevice->SetTransform(D3DTS_VIEW, pModelview);
        
        // setup composite matrix for shader
        D3DXMATRIX matBlendShader;
        D3DXMatrixMultiply(&matBlendShader, pModelview, &matProjection);

		g_pForestManager->UpdateCamera(g_pCurrentNavigation->GetCameraPos( ), (const float*) &matProjection, (const float*) pModelview);
		g_pForestManager->Draw(g_ulRenderBitVector);

        // end the scene
        pd3dDevice->EndScene( );
    }
}


///////////////////////////////////////////////////////////////////////  
//  MsgProc
//
// Before handling window messages, DXUT passes incoming windows 
// messages to the application through this callback function. If the application sets 
// *pbNoFurtherProcessing to TRUE, then DXUT will not process this message.

LRESULT CALLBACK MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool* pbNoFurtherProcessing, void* pUserContext)
{
	unsigned int nX = 0, nY = 0;
	CMouseNavigation::EMouseButton eNavButton = CMouseNavigation::BUTTON_NONE;

	// handle keyboard and mouse events
	nX = int(LOWORD(lParam));
	nY = int(HIWORD(lParam));

#ifdef SPEEDTREE_LOCAL_WIND_DEMO
	static bool bCharging = false;
	static float fChargeStartTime = 0.0f;
#endif
	static bool	bIgnoreNext = false;
	switch (uMsg)
	{
	case WM_LBUTTONDOWN:
		g_pCurrentNavigation->SetShiftKeyState((wParam & MK_SHIFT) != 0);
		g_pCurrentNavigation->SetControlKeyState((wParam & MK_CONTROL) != 0);
		eNavButton = CMouseNavigation::BUTTON_LEFT;
		g_pCurrentNavigation->MouseButton(eNavButton, true, nX, nY);
		SetCapture(hWnd);
		break;
	case WM_LBUTTONUP:
		eNavButton = CMouseNavigation::BUTTON_LEFT;
		g_pCurrentNavigation->MouseButton(eNavButton, false, nX, nY);
		ReleaseCapture( );
		break;
	case WM_RBUTTONDOWN:
		ShowCursor(FALSE);
		g_pCurrentNavigation->SetShiftKeyState((wParam & MK_SHIFT) != 0);
		g_pCurrentNavigation->SetControlKeyState((wParam & MK_CONTROL) != 0);
		eNavButton = CMouseNavigation::BUTTON_RIGHT;
		g_pCurrentNavigation->MouseButton(eNavButton, true, nX, nY);
		SetCapture(hWnd);
		bIgnoreNext = true;
		break;
	case WM_RBUTTONUP:
		ShowCursor(TRUE);
		eNavButton = CMouseNavigation::BUTTON_RIGHT;
		g_pCurrentNavigation->MouseButton(eNavButton, false, nX, nY);
		ReleaseCapture( );
		return true; // override the context menu
		break;
	case WM_MBUTTONDOWN:
		ShowCursor(FALSE);
		g_pCurrentNavigation->SetShiftKeyState((wParam & MK_SHIFT) != 0);
		g_pCurrentNavigation->SetControlKeyState((wParam & MK_CONTROL) != 0);
		eNavButton = CMouseNavigation::BUTTON_MIDDLE;
		g_pCurrentNavigation->MouseButton(eNavButton, true, nX, nY);
		SetCapture(hWnd);
		bIgnoreNext = true;
		break;
	case WM_MBUTTONUP:
		ShowCursor(TRUE);
		eNavButton = CMouseNavigation::BUTTON_MIDDLE;
		g_pCurrentNavigation->MouseButton(eNavButton, false, nX, nY);
		ReleaseCapture( );
		break;
	case WM_MOUSEMOVE:
		{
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
				GetWindowRect(hWnd, &rectWindow);
				POINT ptCenter;
				ptCenter.x = (rectWindow.left + rectWindow.right) / 2;
				ptCenter.y = (rectWindow.bottom + rectWindow.top) / 2;

				if (!bIgnoreNext)
					g_pCurrentNavigation->MouseMotion(ptCursor.x - ptCenter.x, ptCursor.y - ptCenter.y);

				if (ptCursor.x != ptCenter.x || ptCursor.y != ptCenter.y)
				{
					SetCursorPos(ptCenter.x, ptCenter.y);
					bIgnoreNext = false;
				}
			}
		}
		break;
	case WM_KEYDOWN:
		if (wParam >= '1' && wParam <= '9')
		{
			int nIndex = int(wParam - '1');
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
			st_vector_forestp vActiveForests;
			int nNumForests = g_pForestManager->ActiveForests(vActiveForests);

			switch (wParam)
			{
			case 'L': // toggle leaf visibility
				g_ulRenderBitVector ^= CSpeedTreeForest::LEAVES;
				break;
			case 'F': // toggle frond visibility
				g_ulRenderBitVector ^= CSpeedTreeForest::FRONDS;
				break;
			case 'B': // toggle branch visibility       
				g_ulRenderBitVector ^= CSpeedTreeForest::BRANCHES;
				break;
			case 'Z': // toggle billboard visibility
				g_ulRenderBitVector ^= CSpeedTreeForest::BILLBOARDS;
				break;
			case 219: // left square bracket - rotate the trees one way
				{
					for (int nForest = 0; nForest < nNumForests; ++nForest)
					{
						vActiveForests[nForest]->SpinTrees(-0.05f);
						vActiveForests[nForest]->ForceCameraUpdate( );
					}
				}
				break;
			case 221: // right square bracket - rotate the trees the other way
				{
					for (int nForest = 0; nForest < nNumForests; ++nForest)
					{
						vActiveForests[nForest]->SpinTrees(0.05f);
						vActiveForests[nForest]->ForceCameraUpdate( );
					}
				}
				break;
			case 'S':
				g_pCurrentNavigation->MoveBackward( );
				break;
			case 'D':
				g_pCurrentNavigation->MoveRight( );
				break;
			case 'X': // rotate the light
				{
					idv::Vec3 cLightDir(Convert3d(cosf(2.0f * g_fCurrentTime), sinf(2.0f * g_fCurrentTime), 1.0f));
					cLightDir.Normalize( );
					for (int nForest = 0; nForest < nNumForests; ++nForest)
						vActiveForests[nForest]->SetLighting(cLightDir, g_pForestConfig->m_afLightColor, g_pForestConfig->m_fLightScale);
				}
				break;
			case 'A':
				g_pCurrentNavigation->MoveLeft( );
				break;
			case 'W':
				g_pCurrentNavigation->MoveForward( );
				break;
			case 'I':
				{
					for (int nForest = 0; nForest < nNumForests; ++nForest)
						vActiveForests[nForest]->ToggleWireframe( );
				}
				break;
			case 'T':
				{
					for (int nForest = 0; nForest < nNumForests; ++nForest)
						vActiveForests[nForest]->ToggleAlphaTesting( );
				}
				break;
			case 'N':
				{
					for (int nForest = 0; nForest < nNumForests; ++nForest)
						vActiveForests[nForest]->ToggleNormalMapping( );
				}
				break;
#ifdef SPEEDTREE_EXTRAS
			case 'O':
				g_pForestManager->OverlayToggle( );
				g_bDrawOverlay = !g_bDrawOverlay;
				break;
			case 188: // ',' (comma key)  
				if (g_bDrawOverlay)
					g_pForestManager->OverlayZoom(-1.05f);
				break;
			case 190: // '.' (period key)  
				if (g_bDrawOverlay)
					g_pForestManager->OverlayZoom(1.05f);
				break;
#endif
			case 'C': // toggle demo camera
				if (g_pCurrentNavigation == &g_cMouseNavigation)
				{
					g_pCurrentNavigation = &g_cAutoCamera;
					IdvReport("Demo camera activated.\n");
				}
				else
				{
					g_pCurrentNavigation = &g_cMouseNavigation;
					IdvReport("User navigation activated.\n");
				}
				break;
			case 'E':
				g_pCurrentNavigation->ToggleWalking( );
				break;
			case VK_SHIFT:
				g_pCurrentNavigation->SetShiftKeyState(true);
				break;
			case VK_CONTROL:
				g_pCurrentNavigation->SetControlKeyState(true);
				break;
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
			case ' ': // charge up a local wind source
				if (!bCharging)
				{
					fChargeStartTime = g_fCurrentTime;
					bCharging = true;
				}
				break;
			case 38: // up arrow
				g_pLocalWindShotManager->CycleNextShotUp( );
				break;
			case 40: // down arrow
				g_pLocalWindShotManager->CycleNextShotDown( );
				break;
#endif
			}
		}
		break;
	case WM_PAINT:
		break;
	case WM_KEYUP:
		switch (wParam)
		{
		case 'W':
			g_pCurrentNavigation->MoveForward(false);
			break;
		case 'A':
			g_pCurrentNavigation->MoveLeft(false);
			break;
		case 'S':
			g_pCurrentNavigation->MoveBackward(false);
			break;
		case 'D':
			g_pCurrentNavigation->MoveRight(false);
			break;
		case VK_SHIFT:
			g_pCurrentNavigation->SetShiftKeyState(false);
			break;
		case VK_CONTROL:
			g_pCurrentNavigation->SetControlKeyState(false);
			break;
#ifdef SPEEDTREE_LOCAL_WIND_DEMO
		case ' ': // fire a local wind source
			const float* pCameraPos = g_pCurrentNavigation->GetCameraPos( );
			const float* pCameraTrans = g_pCurrentNavigation->GetCameraTransform( );

			g_pLocalWindShotManager->ShootNext(g_fCurrentTime - fChargeStartTime,
				idv::Vec3(-pCameraTrans[2], -pCameraTrans[6], -pCameraTrans[10]),
				idv::Vec3(pCameraPos[0], pCameraPos[1], pCameraPos[2]));

			bCharging = false;
			break;
#endif
		}

		break;
	}

	return S_OK;
}


///////////////////////////////////////////////////////////////////////  
//  KeyboardProc
//
// As a convenience, DXUT inspects the incoming windows messages for
// keystroke messages and decodes the message parameters to pass relevant keyboard
// messages to the application.  The framework does not remove the underlying keystroke 
// messages, which are still passed to the application's MsgProc callback.

void CALLBACK KeyboardProc(UINT nChar, bool bKeyDown, bool bAltDown, void* pUserContext)
{
}


///////////////////////////////////////////////////////////////////////  
//  MouseProc

void CALLBACK MouseProc(bool bLeftButtonDown, bool bRightButtonDown, bool bMiddleButtonDown, bool bSideButton1Down, bool bSideButton2Down, INT nMouseWheelDelta, INT xPos, INT yPos, void* pUserContext)
{

}


///////////////////////////////////////////////////////////////////////  
//  OnLostDevice
//
// This callback function will be called immediately after the Direct3D device has 
// entered a lost state and before IDirect3DDevice9::Reset is called. Resources created
// in the OnResetDevice callback should be released here, which generally includes all 
// D3DPOOL_DEFAULT resources. See the "Lost Devices" section of the documentation for 
// information about lost devices.

void CALLBACK OnLostDevice(void* pUserContext)
{
	if (g_pForestManager)
		g_pForestManager->OnLostDevice( );
}


///////////////////////////////////////////////////////////////////////  
//  OnDestroyDevice
//
// This callback function will be called immediately after the Direct3D device has 
// been destroyed, which generally happens as a result of application termination or 
// windowed/full screen toggles. Resources created in the OnCreateDevice callback 
// should be released here, which generally includes all D3DPOOL_MANAGED resources. 

void CALLBACK OnDestroyDevice(void* pUserContext)
{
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
		printf(", %.1f ms local compute\n",	sSum.m_fLocalComputeTime);
#else
		printf("\n");
#endif

		fLastReportTime = g_fCurrentTime;
		nFrameCount = 0;
	}
}


///////////////////////////////////////////////////////////////////////  
//  CommandLineToArgvA
//
// Taken from: http://alter.org.ua/docs/win/args/index.php?lang=en - not
// formatted to IDV/SpeedTree coding standard.

PCHAR* CommandLineToArgvA(PCHAR CmdLine, int* _argc)
{
	PCHAR* argv;
	PCHAR  _argv;
	ULONG   len;
	ULONG   argc;
	CHAR   a;
	ULONG   i, j;

	BOOLEAN  in_QM;
	BOOLEAN  in_TEXT;
	BOOLEAN  in_SPACE;

	len = (ULONG) strlen(CmdLine);
	i = ((len+2)/2)*sizeof(PVOID) + sizeof(PVOID);

	argv = (PCHAR*)GlobalAlloc(GMEM_FIXED,
		i + (len+2)*sizeof(CHAR));

	_argv = (PCHAR)(((PUCHAR)argv)+i);

	argc = 0;
	argv[argc] = _argv;
	in_QM = FALSE;
	in_TEXT = FALSE;
	in_SPACE = TRUE;
	i = 0;
	j = 0;

	a = CmdLine[i];
	while(a) {
		if(in_QM) {
			if(a == '\"') {
				in_QM = FALSE;
			} else {
				_argv[j] = a;
				j++;
			}
		} else {
			switch(a) {
				case '\"':
					in_QM = TRUE;
					in_TEXT = TRUE;
					if(in_SPACE) {
						argv[argc] = _argv+j;
						argc++;
					}
					in_SPACE = FALSE;
					break;
				case ' ':
				case '\t':
				case '\n':
				case '\r':
					if(in_TEXT) {
						_argv[j] = '\0';
						j++;
					}
					in_TEXT = FALSE;
					in_SPACE = TRUE;
					break;
				default:
					in_TEXT = TRUE;
					if(in_SPACE) {
						argv[argc] = _argv+j;
						argc++;
					}
					_argv[j] = a;
					j++;
					in_SPACE = FALSE;
					break;
			}
		}
		i++;
		a = CmdLine[i];
	}
	_argv[j] = '\0';
	argv[argc] = NULL;

	(*_argc) = argc;
	return argv;
}

