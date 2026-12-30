// GT5 Course Maker: OpenGL 3.3 straight from Windows' opengl32.dll, no library. The 3D view draws into a buffer of its own
// (View3D.cs), so the only window it needs is one of 16 x 16 dots that is never shown.
using System;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;

namespace Gt5CourseMaker
{
    static class Gl
    {
        public const int DEPTH_BUFFER_BIT = 0x100, COLOR_BUFFER_BIT = 0x4000, TRIANGLES = 4, TRIANGLE_STRIP = 5, LINES = 1, LEQUAL = 0x203, LESS = 0x201, ALWAYS = 0x207,
            SRC_ALPHA = 0x302, ONE_MINUS_SRC_ALPHA = 0x303, ONE = 1, FRONT = 0x404, BACK = 0x405, CULL_FACE = 0xB44, DEPTH_TEST = 0xB71, BLEND = 0xBE2, POLYGON_OFFSET_FILL = 0x8037,
            TEXTURE_2D = 0xDE1, UNSIGNED_BYTE = 0x1401, UNSIGNED_INT = 0x1405, FLOAT = 0x1406, RGBA = 0x1908, BGRA = 0x80E1, RGBA8 = 0x8058, RGBA16F = 0x881A, R11F_G11F_B10F = 0x8C3A, RGB = 0x1907,
            DEPTH_COMPONENT = 0x1902, DEPTH_COMPONENT24 = 0x81A6, DEPTH_COMPONENT32F = 0x8CAC, NEAREST = 0x2600, LINEAR = 0x2601, LINEAR_MIPMAP_LINEAR = 0x2703, TEXTURE_MAG_FILTER = 0x2800, TEXTURE_MIN_FILTER = 0x2801,
            TEXTURE_WRAP_S = 0x2802, TEXTURE_WRAP_T = 0x2803, REPEAT = 0x2901, CLAMP_TO_EDGE = 0x812F, TEXTURE_COMPARE_MODE = 0x884C, TEXTURE_COMPARE_FUNC = 0x884D, COMPARE_REF_TO_TEXTURE = 0x884E,
            TEXTURE0 = 0x84C0, ARRAY_BUFFER = 0x8892, ELEMENT_ARRAY_BUFFER = 0x8893, PIXEL_PACK_BUFFER = 0x88EB, STATIC_DRAW = 0x88E4, STREAM_DRAW = 0x88E0, STREAM_READ = 0x88E1, DYNAMIC_DRAW = 0x88E8,
            FRAGMENT_SHADER = 0x8B30, VERTEX_SHADER = 0x8B31, COMPILE_STATUS = 0x8B81, LINK_STATUS = 0x8B82, FRAMEBUFFER = 0x8D40, READ_FRAMEBUFFER = 0x8CA8, DRAW_FRAMEBUFFER = 0x8CA9, RENDERBUFFER = 0x8D41,
            COLOR_ATTACHMENT0 = 0x8CE0, DEPTH_ATTACHMENT = 0x8D00, FRAMEBUFFER_COMPLETE = 0x8CD5, MAP_READ_BIT = 1, MAX_SAMPLES = 0x8D57, TEXTURE_MAX_ANISOTROPY = 0x84FE, MAX_TEXTURE_MAX_ANISOTROPY = 0x84FF,
            SAMPLE_ALPHA_TO_COVERAGE = 0x809E, MULTISAMPLE = 0x809D, VENDOR = 0x1F00, RENDERER = 0x1F01, VERSION = 0x1F02, TEXTURE_2D_ARRAY = 0x8C1A, PACK_ALIGNMENT = 0xD05, SYNC_GPU_COMMANDS_COMPLETE = 0x9117,
            TEXTURE_MAX_LEVEL = 0x813D, DEPTH_CLAMP = 0x864F, NONE = 0, TEXTURE_BORDER_COLOR = 0x1004, CLAMP_TO_BORDER = 0x812D, R8 = 0x8229, RED = 0x1903;

        const string L = "opengl32.dll";
        [DllImport(L)] public static extern void glClear(int m);
        [DllImport(L)] public static extern void glClearColor(float r, float g, float b, float a);
        [DllImport(L)] public static extern void glEnable(int c);
        [DllImport(L)] public static extern void glDisable(int c);
        [DllImport(L)] public static extern void glBlendFunc(int s, int d);
        [DllImport(L)] public static extern void glDepthFunc(int f);
        [DllImport(L)] public static extern void glDepthMask(bool w);
        [DllImport(L)] public static extern void glColorMask(bool r, bool g, bool b, bool a);
        [DllImport(L)] public static extern void glCullFace(int m);
        [DllImport(L)] public static extern void glPolygonOffset(float f, float u);
        [DllImport(L)] public static extern void glViewport(int x, int y, int w, int h);
        [DllImport(L)] public static extern void glGenTextures(int n, int[] t);
        [DllImport(L)] public static extern void glDeleteTextures(int n, int[] t);
        [DllImport(L)] public static extern void glBindTexture(int t, int id);
        [DllImport(L)] public static extern void glTexImage2D(int t, int level, int ifmt, int w, int h, int border, int fmt, int type, byte[] d);
        [DllImport(L)] public static extern void glTexParameteri(int t, int p, int v);
        [DllImport(L)] public static extern void glTexParameterfv(int t, int p, float[] v);
        [DllImport(L)] public static extern void glDrawArrays(int m, int first, int n);
        [DllImport(L)] public static extern void glDrawElements(int m, int n, int type, IntPtr off);
        [DllImport(L)] public static extern void glReadPixels(int x, int y, int w, int h, int fmt, int type, IntPtr d);
        [DllImport(L)] public static extern void glReadPixels(int x, int y, int w, int h, int fmt, int type, byte[] d);
        [DllImport(L)] public static extern void glPixelStorei(int p, int v);
        [DllImport(L)] public static extern void glGetIntegerv(int p, int[] v);
        [DllImport(L)] public static extern IntPtr glGetString(int n);
        [DllImport(L)] public static extern int glGetError();
        [DllImport(L)] public static extern void glFinish();
        [DllImport(L)] public static extern void glFlush();
        [DllImport(L)] public static extern void glDrawBuffer(int b);
        [DllImport(L)] public static extern void glReadBuffer(int b);

        public delegate void VI(int a); public delegate void VII(int a, int b); public delegate void VIII(int a, int b, int c); public delegate void VIA(int n, int[] a);
        public delegate void BufferDataF(int t, IntPtr size, float[] d, int usage); public delegate void BufferDataI(int t, IntPtr size, int[] d, int usage); public delegate void BufferDataP(int t, IntPtr size, IntPtr d, int usage);
        public delegate void AttribPointer(int i, int n, int type, bool norm, int stride, IntPtr off);
        public delegate void DrawArraysInst(int m, int first, int n, int inst); public delegate void DrawElementsInst(int m, int n, int type, IntPtr off, int inst);
        public delegate int II(int a); public delegate int I0();
        public delegate void ShaderSource(int s, int n, string[] src, int[] len);
        public delegate void GetIv(int s, int p, int[] v); public delegate void GetLog(int s, int max, out int len, StringBuilder log);
        public delegate int GetLoc(int p, string name);
        public delegate void U1i(int l, int a); public delegate void U1f(int l, float a); public delegate void U2f(int l, float a, float b); public delegate void U3f(int l, float a, float b, float c); public delegate void U4f(int l, float a, float b, float c, float d);
        public delegate void UM(int l, int n, bool t, float[] m); public delegate void Ufv(int l, int n, float[] v);
        public delegate void FbTex(int t, int att, int tt, int tex, int level); public delegate void FbLayer(int t, int att, int tex, int level, int layer); public delegate void FbRb(int t, int att, int rt, int rb);
        public delegate void RbStore(int t, int fmt, int w, int h); public delegate void RbStoreMs(int t, int s, int fmt, int w, int h);
        public delegate void Blit(int a, int b, int c, int d, int e, int f, int g, int h, int mask, int filter);
        public delegate IntPtr MapRange(int t, IntPtr off, IntPtr len, int access); public delegate bool Unmap(int t);
        public delegate void Tex3D(int t, int level, int ifmt, int w, int h, int d, int border, int fmt, int type, byte[] p);
        public delegate void TexSub3D(int t, int level, int x, int y, int z, int w, int h, int d, int fmt, int type, byte[] p);
        public delegate IntPtr Fence(int c, int f); public delegate int WaitSync(IntPtr s, int f, ulong t); public delegate void DelSync(IntPtr s);
        public delegate void BindLoc(int p, int i, string n);

#pragma warning disable 649
        // filled by name, "gl" + the field's name
        public static VI ActiveTexture, BindVertexArray, EnableVertexAttribArray, UseProgram, CompileShader, LinkProgram, DeleteShader, DeleteProgram, GenerateMipmap;
        public static VII BindBuffer, BindFramebuffer, BindRenderbuffer, AttachShader, VertexAttribDivisor;
        public static VIA GenBuffers, DeleteBuffers, GenVertexArrays, DeleteVertexArrays, GenFramebuffers, DeleteFramebuffers, GenRenderbuffers, DeleteRenderbuffers;
        [Named("glBufferData")] public static BufferDataF BufferF; [Named("glBufferData")] public static BufferDataI BufferI; [Named("glBufferData")] public static BufferDataP BufferP;
        public static AttribPointer VertexAttribPointer; public static DrawArraysInst DrawArraysInstanced; public static DrawElementsInst DrawElementsInstanced;
        public static II CreateShader, CheckFramebufferStatus; public static I0 CreateProgram;
        [Named("glShaderSource")] public static ShaderSource Source; public static GetIv GetShaderiv, GetProgramiv; public static GetLog GetShaderInfoLog, GetProgramInfoLog;
        public static GetLoc GetUniformLocation; public static BindLoc BindAttribLocation;
        public static U1i Uniform1i; public static U1f Uniform1f; public static U2f Uniform2f; public static U3f Uniform3f; public static U4f Uniform4f; public static UM UniformMatrix4fv; public static Ufv Uniform3fv;
        public static FbTex FramebufferTexture2D; public static FbLayer FramebufferTextureLayer; public static FbRb FramebufferRenderbuffer; public static RbStore RenderbufferStorage; public static RbStoreMs RenderbufferStorageMultisample;
        public static Blit BlitFramebuffer; public static MapRange MapBufferRange; public static Unmap UnmapBuffer; public static Tex3D TexImage3D; public static TexSub3D TexSubImage3D;
        [Named("glFenceSync")] public static Fence FenceSync; [Named("glClientWaitSync")] public static WaitSync ClientWaitSync; public static DelSync DeleteSync;

#pragma warning restore 649
        [AttributeUsage(AttributeTargets.Field)]
        class NamedAttribute : Attribute { public readonly string Name; public NamedAttribute(string n) { Name = n; } }

        // ---- the hidden window and its context -------------------------------------------------------------------------
        [StructLayout(LayoutKind.Sequential)]
        struct Pfd
        {
            public short Size, Version; public int Flags; public byte Type, Color, r1, r2, r3, r4, r5, r6, Alpha, a2, Acc, c1, c2, c3, c4, Depth, Stencil, Aux, Layer, Res; public int m1, m2, m3;
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct WndClass { public int Style; public WndProc Proc; public int X1, X2; public IntPtr Inst, Icon, Cursor, Brush; public string Menu, Name; }
        delegate IntPtr WndProc(IntPtr h, uint m, IntPtr w, IntPtr l);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern ushort RegisterClassW(ref WndClass c);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateWindowExW(int ex, string cls, string name, uint style, int x, int y, int w, int h, IntPtr parent, IntPtr menu, IntPtr inst, IntPtr p);
        [DllImport("user32.dll")] static extern IntPtr DefWindowProcW(IntPtr h, uint m, IntPtr w, IntPtr l);
        [DllImport("user32.dll")] static extern bool DestroyWindow(IntPtr h);
        [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
        [DllImport("gdi32.dll")] static extern int ChoosePixelFormat(IntPtr dc, ref Pfd p);
        [DllImport("gdi32.dll")] static extern bool SetPixelFormat(IntPtr dc, int f, ref Pfd p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetModuleHandleW(string n);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr LoadLibraryW(string n);
        [DllImport(L)] static extern IntPtr wglCreateContext(IntPtr dc);
        [DllImport(L)] static extern bool wglMakeCurrent(IntPtr dc, IntPtr rc);
        [DllImport(L)] static extern bool wglDeleteContext(IntPtr rc);
        [DllImport(L, CharSet = CharSet.Ansi)] static extern IntPtr wglGetProcAddress(string n);
        delegate IntPtr CreateAttribs(IntPtr dc, IntPtr share, int[] a);

        static readonly WndProc proc = DefWindowProcW;
        static IntPtr wnd, dc, rc;
        public static string Card = "";

        // Called once, on the thread that draws. False: no OpenGL 3.3 here; why says what was missing.
        public static bool Start(out string why)
        {
            why = null;
            try
            {
                LoadLibraryW(L);
                var wc = new WndClass { Style = 0x20, Proc = proc, Inst = GetModuleHandleW(null), Name = "GT5CourseMaker3D" };
                RegisterClassW(ref wc);
                wnd = CreateWindowExW(0, wc.Name, "", 0x80000000u, 0, 0, 16, 16, IntPtr.Zero, IntPtr.Zero, wc.Inst, IntPtr.Zero);      // a pop-up without WS_VISIBLE
                if (wnd == IntPtr.Zero) { why = "window"; return false; }
                dc = GetDC(wnd);
                var p = new Pfd { Size = 40, Version = 1, Flags = 0x4 | 0x20 | 0x1, Color = 32, Depth = 24 };
                int f = ChoosePixelFormat(dc, ref p);
                if (f == 0 || !SetPixelFormat(dc, f, ref p)) { why = "pixel format"; return false; }
                var first = wglCreateContext(dc);
                if (first == IntPtr.Zero || !wglMakeCurrent(dc, first)) { why = "context"; return false; }
                var ca = wglGetProcAddress("wglCreateContextAttribsARB");
                if (Bad(ca)) { why = "OpenGL " + Text(VERSION); wglMakeCurrent(IntPtr.Zero, IntPtr.Zero); wglDeleteContext(first); return false; }
                var make = (CreateAttribs)Marshal.GetDelegateForFunctionPointer(ca, typeof(CreateAttribs));
                rc = make(dc, IntPtr.Zero, new[] { 0x2091, 3, 0x2092, 3, 0x9126, 1, 0 });           // 3.3, core
                wglMakeCurrent(IntPtr.Zero, IntPtr.Zero); wglDeleteContext(first);
                if (rc == IntPtr.Zero || !wglMakeCurrent(dc, rc)) { why = "OpenGL 3.3"; return false; }
                foreach (var fi in typeof(Gl).GetFields(BindingFlags.Public | BindingFlags.Static))
                {
                    if (!typeof(Delegate).IsAssignableFrom(fi.FieldType)) continue;
                    var nm = (NamedAttribute)Attribute.GetCustomAttribute(fi, typeof(NamedAttribute));
                    string name = nm != null ? nm.Name : "gl" + fi.Name;
                    var a = wglGetProcAddress(name);
                    if (Bad(a)) { why = name; return false; }
                    fi.SetValue(null, Marshal.GetDelegateForFunctionPointer(a, fi.FieldType));
                }
                Card = Text(RENDERER);
                return true;
            }
            catch (Exception e) { why = e.Message; return false; }
        }
        static bool Bad(IntPtr p) { long v = p.ToInt64(); return v >= -1 && v <= 3; }
        public static string Text(int what) { var p = glGetString(what); return p == IntPtr.Zero ? "" : Marshal.PtrToStringAnsi(p); }
        public static void Stop()
        {
            wglMakeCurrent(IntPtr.Zero, IntPtr.Zero);
            if (rc != IntPtr.Zero) wglDeleteContext(rc);
            if (wnd != IntPtr.Zero) DestroyWindow(wnd);
            rc = wnd = IntPtr.Zero;
        }

        // ---- small helpers ------------------------------------------------------------------------------------------------
        public static int One(VIA gen) { var a = new int[1]; gen(1, a); return a[0]; }
        public static int NewTexture() { var a = new int[1]; glGenTextures(1, a); return a[0]; }
        public static int GetInt(int p) { var a = new int[4]; glGetIntegerv(p, a); return a[0]; }

        public static int Program(string vs, string fs, string name)
        {
            int p = CreateProgram();
            AttachShader(p, Compile(VERTEX_SHADER, vs, name)); AttachShader(p, Compile(FRAGMENT_SHADER, fs, name));
            string[] at = { "aPos", "aNrm", "aDat", "iA", "iB" };
            for (int i = 0; i < at.Length; i++) BindAttribLocation(p, i, at[i]);
            LinkProgram(p);
            var ok = new int[1]; GetProgramiv(p, LINK_STATUS, ok);
            if (ok[0] == 0) { var sb = new StringBuilder(4096); int n; GetProgramInfoLog(p, 4096, out n, sb); throw new InvalidOperationException(name + ": " + sb); }
            return p;
        }
        static int Compile(int type, string src, string name)
        {
            int s = CreateShader(type);
            Source(s, 1, new[] { src }, null); CompileShader(s);
            var ok = new int[1]; GetShaderiv(s, COMPILE_STATUS, ok);
            if (ok[0] == 0) { var sb = new StringBuilder(4096); int n; GetShaderInfoLog(s, 4096, out n, sb); throw new InvalidOperationException(name + (type == VERTEX_SHADER ? " vs: " : " fs: ") + sb); }
            return s;
        }
    }
}
