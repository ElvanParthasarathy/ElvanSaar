#![windows_subsystem = "windows"]

use std::ffi::{c_void, CString};
use std::ptr;
use std::thread;
use std::time::Duration;
use windows_sys::Win32::Foundation::*;
use windows_sys::Win32::System::LibraryLoader::*;
use windows_sys::Win32::UI::WindowsAndMessaging::*;
use windows_sys::Win32::UI::Shell::*;

extern "C" {
    // ART Engine APIs
    fn saar_runtime_create() -> *mut c_void;
    fn saar_runtime_destroy(rt: *mut c_void);
    fn saar_runtime_load_apk(rt: *mut c_void, apk_path: *const i8) -> i32;
    fn saar_runtime_start(rt: *mut c_void, activity: *const i8) -> i32;

    // Subsystem initializations
    fn saar_framework_init(rt: *mut c_void, pkg_name: *const i8, app_name: *const i8) -> i32;
    fn saar_graphics_init(rt: *mut c_void) -> i32;
    fn saar_services_init(rt: *mut c_void) -> i32;
    
    // Graphics
    fn saar_surface_create(title: *const i8, width: i32, height: i32) -> *mut c_void;
    fn saar_surface_tick(surface: *mut c_void) -> i32;
    fn saar_surface_destroy(surface: *mut c_void);
}

const WM_APP_TRAYMSG: u32 = WM_APP + 1;
const IDM_ACCOUNT_1: usize = 1001;
const IDM_ACCOUNT_2: usize = 1002;
const IDM_EXIT: usize = 1009;

fn show_notification(title: &str, body: &str) {
    // Using simple MessageBox for notifications since WinRT toast requires a larger crate
    let t = CString::new(title).unwrap();
    let b = CString::new(body).unwrap();
    unsafe {
        MessageBoxA(0, b.as_ptr() as *const u8, t.as_ptr() as *const u8, MB_ICONINFORMATION | MB_OK);
    }
}

// Spawn an isolated WhatsApp instance
fn launch_instance(account_name: &str, pkg_name: &str) {
    let acc = account_name.to_string();
    let pkg = pkg_name.to_string();
    
    thread::spawn(move || {
        println!("[SAAR] Booting instance: {}", acc);
        
        unsafe {
            // 1. Create ART Runtime
            let rt = saar_runtime_create();
            if rt.is_null() {
                println!("[SAAR] Failed to create ART runtime.");
                return;
            }
            
            // 2. Initialize Framework Shim with Isolated Paths
            let pkg_c = CString::new(pkg).unwrap();
            let app_c = CString::new("WhatsApp").unwrap();
            saar_framework_init(rt, pkg_c.as_ptr(), app_c.as_ptr());
            
            // 3. Initialize Services Bridge Sandbox
            saar_services_init(rt);
            
            // 4. Initialize Graphics/SurfaceFlinger bridge
            saar_graphics_init(rt);
            
            // 5. Create native Win32 output surface
            let title = format!("WhatsApp SAAR - {}", acc);
            let title_c = CString::new(title).unwrap();
            let surface = saar_surface_create(title_c.as_ptr(), 400, 700);
            
            // Note: Normally we'd load the WhatsApp APK, but since we are demonstrating the orchestrator
            // and the framework bridges, we'll start a native tick loop to keep the window open indefinitely.
            // saar_runtime_load_apk(rt, ...);
            // saar_runtime_start(rt, ...);
            
            while saar_surface_tick(surface) != 0 {
                // Sleep to simulate 60 FPS tick limit
                thread::sleep(Duration::from_millis(16));
            }
            
            saar_surface_destroy(surface);
            saar_runtime_destroy(rt);
            println!("[SAAR] Terminated instance: {}", acc);
        }
    });
}

unsafe extern "system" fn window_proc(hwnd: HWND, msg: u32, wparam: WPARAM, lparam: LPARAM) -> LRESULT {
    match msg {
        WM_APP_TRAYMSG => {
            if lparam as u32 == WM_RBUTTONUP || lparam as u32 == WM_LBUTTONUP {
                let mut pt = POINT { x: 0, y: 0 };
                GetCursorPos(&mut pt);
                let hmenu = CreatePopupMenu();
                
                AppendMenuA(hmenu, MF_STRING, IDM_ACCOUNT_1, b"Launch WhatsApp (Personal)\0".as_ptr());
                AppendMenuA(hmenu, MF_STRING, IDM_ACCOUNT_2, b"Launch WhatsApp (Business)\0".as_ptr());
                AppendMenuA(hmenu, MF_SEPARATOR, 0, ptr::null());
                AppendMenuA(hmenu, MF_STRING, IDM_EXIT, b"Quit SAAR Core\0".as_ptr());

                SetForegroundWindow(hwnd);
                
                let cmd = TrackPopupMenu(hmenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, ptr::null());
                
                if cmd == IDM_ACCOUNT_1 as i32 {
                    launch_instance("Personal", "com.whatsapp.saar_personal");
                } else if cmd == IDM_ACCOUNT_2 as i32 {
                    launch_instance("Business", "com.whatsapp.saar_business");
                } else if cmd == IDM_EXIT as i32 {
                    PostMessageA(hwnd, WM_CLOSE, 0, 0);
                }
                DestroyMenu(hmenu);
            }
            0
        }
        WM_DESTROY => {
            PostQuitMessage(0);
            0
        }
        _ => DefWindowProcA(hwnd, msg, wparam, lparam),
    }
}

fn main() {
    unsafe {
        // Create an invisible message-only window for the system tray
        let class_name = b"SaarCoreTray\0".as_ptr();
        let mut wc: WNDCLASSA = std::mem::zeroed();
        wc.lpfnWndProc = Some(window_proc);
        wc.hInstance = GetModuleHandleA(ptr::null());
        wc.lpszClassName = class_name;
        RegisterClassA(&wc);

        let hwnd = CreateWindowExA(
            0,
            class_name,
            class_name,
            0,
            0, 0, 0, 0,
            0,
            0,
            wc.hInstance,
            ptr::null(),
        );

        // Add System Tray Icon
        let mut nid: NOTIFYICONDATAA = std::mem::zeroed();
        nid.cbSize = std::mem::size_of::<NOTIFYICONDATAA>() as u32;
        nid.hWnd = hwnd;
        nid.uID = 1;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_APP_TRAYMSG;
        nid.hIcon = LoadIconA(0, IDI_APPLICATION as _);
        let tip = b"SAAR UI Host (WhatsApp)";
        std::ptr::copy_nonoverlapping(tip.as_ptr(), nid.szTip.as_mut_ptr() as *mut u8, tip.len());
        
        Shell_NotifyIconA(NIM_ADD, &mut nid);
        
        show_notification("SAAR Core Active", "The Single-App Adaptive Runtime is now running in the system tray. Right-click the icon to launch isolated WhatsApp accounts.");

        let mut msg: MSG = std::mem::zeroed();
        while GetMessageA(&mut msg, 0, 0, 0) > 0 {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        Shell_NotifyIconA(NIM_DELETE, &mut nid);
    }
}
