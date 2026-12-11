using System.Diagnostics.Metrics;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics.X86;

using static WW.VV.Adapters.FUSE.PInvoke;
using static WW.VV.Common.Native.Linux.PosixPInvoke;

namespace WW.VV.Adapters.FUSE
{
    public enum PrintLineEndingFormat : uint
    {
        Implicit = 0,
        Unix = 1,
        Windows = 2,
        Mac = 3
    };

    /// <summary>
    /// Wrapper for accessing the native API functionality.
    /// </summary>
    public partial class PInvoke
    {
        public enum ApiLogLevel : uint
        {
            Verbose = 0,
            Trace = 0,
            Debug = 1,
            Info = 2,
            Warning = 3,
            Error = 4,
            Fatal = 5,
        }

        public enum FuseFlags : uint
        {
            None = 0,
            /// <summary>
            /// If set, Fuse lib debug trace is enabled for the volume
            /// </summary>
            FuseLibDebug = 1,
            /// <summary>
            /// If set, per thread device descriptor is used for kernel IO exchange to improve performance
            /// </summary>
            PerThreadDeviceDescriptor = 2,
            AutoXAttr = 8,

            ParallelDirOps = 16,
            WriteBack = 32,
            DarwinThreadSafe = 64,
            DefaultPermissions = 128
        };

        public enum ApiResult : uint
        {
            Success = 0,
            Error = 1,
        }
        public enum IoResult : uint
        {
            SUCCESS = 0,
            ENOENT = 2,
            EIO = 5,

            EACCES = 13,
            EEXIST = 17,
            EINVAL = 22,
            ERANGE = 34,
            ENOSYS = 38,
            ENOTEMPTY = 39,

            ENODATA = 61,
            ENOATTR = 93,

            COMPLETES_ASYNCHRONOUSLY = 0xffffffff,
        };

        public enum XAttrFlags : uint
        {
            None = 0,
            XATTR_CREATE = 1,
            XATTR_REPLACE = 2
        };

        public enum IoAttributeFlags : uint
        {
            S_IFDIR = 0x4000,
            S_IFREG = 0x8000,
        }

        public enum IoPermissionFlags : uint
        {
            S_755 = 0x1ED,
            S_444 = 0x124,
        }
        public enum IoAccessFlags : uint
        {
            O_RDONLY = 0,
            O_WRONLY = 1,
            O_RDWR = 2,
            O_ACCMODE = 3,
        };

        [Flags]
        public enum FuseOpenFlags : uint
        {
            // Access modes (mutually exclusive mask)
            O_RDONLY = 0x0000,
            O_WRONLY = 0x0001,
            O_RDWR = 0x0002,
            O_ACCMODE = 0x0003,

            // Creation / existence
            O_CREAT = 0x0040,
            O_EXCL = 0x0080,
            O_NOCTTY = 0x0100,
            O_TRUNC = 0x0200,

            // File status flags
            O_APPEND = 0x0400,
            O_NONBLOCK = 0x0800,
            O_DSYNC = 0x1000,
            O_SYNC = 0x101000, // O_SYNC = O_DSYNC | 0x100000
            O_RSYNC = 0x2000,

            // File creation mode
            O_DIRECTORY = 0x4000,
            O_NOFOLLOW = 0x8000,
            O_CLOEXEC = 0x80000,

            // Linux-specific
            O_DIRECT = 0x40000,
            O_LARGEFILE = 0x10000,
            O_NOATIME = 0x40000, // same bit as O_DIRECT on some archs
            O_PATH = 0x200000,
            O_TMPFILE = 0x4100000 // O_TMPFILE = 020000000 | O_DIRECTORY
        }

        // https://elixir.bootlin.com/linux/v4.9.33/source/include/uapi/linux/fs.h#L41
        public enum ApiRenameFlags : uint
        {
            None = 0,
            RENAME_NOREPLACE = 1 << 0,
            RENAME_EXCHANGE = 1 << 1,
            RENAME_WHITEOUT = 1 << 2,
        }

        /// <summary>
        /// File info used for Open/Read/..?
        /// </summary>
        public struct ApiFsoInfo
        {
            [MarshalAs(UnmanagedType.I1)]
            public bool Valid;
            public uint Flags;
            public ulong ContextTag;
        };

        public enum TimeUpdateMode: uint
        {
            UseTs = 0,
            Current = 1,
            Omit = 2
        };

        [StructLayout(LayoutKind.Sequential)]
        public struct ApiTimeInfo
        {
            public TimeUpdateMode Mode;
            public ulong Seconds;
            public ulong NanoSeconds;
        };

        [Flags]
        public enum ApiFileAccessMode : uint
        {
            S_IRWXU = 0x00001C0,    /* RWX mask for owner */
            S_IRUSR = 0x000100,     /* R for owner */
            S_IWUSR = 0x000080,    /* W for owner */
            S_IXUSR = 0x000040,    /* X for owner */

            S_IRWXG = 0x0000038,    /* RWX mask for group */
            S_IRGRP = 0x0000020,    /* R for group */
            S_IWGRP = 0x0000010,    /* W for group */
            S_IXGRP = 0x000008,    /* X for group */

            S_IRWXO = 0x000007,   /* RWX mask for other */
            S_IROTH = 0x000004,    /* R for other */
            S_IWOTH = 0x000002,    /* W for other */
            S_IXOTH = 0x000001,    /* X for other */

            S_ISUID = 0x000800,    /* set user id on execution */
            S_ISGID = 0x000400,    /* set group id on execution */
            S_ISVTX = 0x000200,    /* save swapped text even after use */
        };

        /// <summary>
        /// Stat info used for Fuse's GetAttr.
        /// </summary>
        [StructLayout(LayoutKind.Sequential)]
        public struct ApiFsoStatInfo
        {
            public uint StMode;
            public uint StNLink;
            public ulong StSize;

            public ulong DeviceID;            /* ID of device containing file */
            public ulong INodeNumber;         /* Inode number */

            public ulong OwningUserID;        /* User ID of owner */
            public ulong OwningGroupID;       /* Group ID of owner */
            // dev_t      st_rdev;     				/* Device ID (if special file) */
            public ulong BlockSize;           /* Block size for filesystem I/O */
            public ulong BlockCount;          /* Number of 512 B blocks allocated */
            public ApiTimeInfo LastAccessTime;           /* Time of last access */
            public ApiTimeInfo LastModificationTime;     /* Time of last modification */
            public ApiTimeInfo LastStatusChangeTime; 	/* Time of last status change */
        }

        [Flags]
        public enum SetAttributeFlags: int
        {
            FUSE_SET_ATTR_MODE = (1 << 0),
            FUSE_SET_ATTR_UID = (1 << 1),
            FUSE_SET_ATTR_GID = (1 << 2),
            FUSE_SET_ATTR_SIZE = (1 << 3),
            FUSE_SET_ATTR_ATIME = (1 << 4),
            FUSE_SET_ATTR_MTIME = (1 << 5),
            FUSE_SET_ATTR_ATIME_NOW = (1 << 7),
            FUSE_SET_ATTR_MTIME_NOW = (1 << 8),
            FUSE_SET_ATTR_FORCE = (1 << 9),
            FUSE_SET_ATTR_CTIME = (1 << 10),
            FUSE_SET_ATTR_KILL_SUID = (1 << 11),
            FUSE_SET_ATTR_KILL_SGID = (1 << 12),
            FUSE_SET_ATTR_FILE = (1 << 13),
            FUSE_SET_ATTR_KILL_PRIV = (1 << 14),
            FUSE_SET_ATTR_OPEN = (1 << 15),
            FUSE_SET_ATTR_TIMES_SET = (1 << 16),
            FUSE_SET_ATTR_TOUCH = (1 << 17),
            FUSE_SET_ATTR_BTIME = (1 << 28),      // OSX-specific
            FUSE_SET_ATTR_BKUPTIME = (1 << 30),      // OSX-specific
            FUSE_SET_ATTR_FLAGS = (1 << 31),      // OSX-specific
        }

        [Flags]
        public enum FsMountFlags
        {
            ST_RDONLY = 0x1,
            ST_NOSUID = 0x2,
            ST_NODEV = 0x4,
            ST_NOEXEC = 0x8,
            ST_SYNCHRONOUS = 0x10,
            ST_VALID = 0x20,
            ST_MANDLOCK = 0x40,
            ST_NOATIME = 0x400,
            ST_NODIRATIME = 0x800,
            ST_RELATIME = 0x1000,
        }

        /// <summary>
        /// Stat info used for Fuse's file system stats (`StatFS`).
        /// </summary>
        [StructLayout(LayoutKind.Sequential)]
        public struct ApiFsStatInfo
        {
            public ulong BlockSize;
            public ulong FragmentSize;
            public ulong TotalBlocks;
            public ulong FreeBlocks;
            public ulong FreeBlocksForUnpriviledgedUser;
            public ulong TotalInodes;
            public ulong FreeInodes;
            public ulong FreeInodesForUnpriviledgedUser;
            public ulong FileSystemId;
            public uint MaximumNameLength;
            public FsMountFlags MountFlags;
        }

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void LoggerNativeCallback(ApiLogLevel level, string message);

        /// <summary>
        /// Callback invoked by read dir impl to try-insert entry into buffer.
        /// </summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate bool Fuse_FillDirectoryEntry(IntPtr proxy, string name, ref ApiFsoStatInfo stbuf, nint dummy);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate bool Fuse_LowLevel_FillDirectoryEntry(IntPtr request, IntPtr buffer, nint bufferSize, string name, ref ApiFsoStatInfo stbuf, nint offset, ref nint entrySize);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int Fuse_getattrImpl(string path, ref ApiFsoStatInfo stbuf, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_openImpl(string path, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_CreateCallback(string path, ApiFileAccessMode mode, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int Fuse_readImpl(string path, IntPtr buf, nint size, nint offset, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int Fuse_WriteCallback(string path, IntPtr buf, nint size, nint offset, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_ReadDirCallback(string path, IntPtr proxy, Fuse_FillDirectoryEntry filler, nint offset, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_TruncateCallback(string path, nint truncationOffset, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_MkDirCallback(string path, ApiFileAccessMode mode);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_UnlinkCallback(string path);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_ReleaseCallback(string path, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_ChangeOwnerCallback(string path, ulong uid, ulong gid, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_ChmodCallback(string path, ApiFileAccessMode mode, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_UTimeNsCallback(string path, ref ApiTimeInfo time1, ref ApiTimeInfo time2, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_RmDir(string path);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_OpenDir(string path, ref ApiFsoInfo fileInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_Rename(string path, string newPath, ApiRenameFlags flags);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_GetExtendedAttributeNames(string path, IntPtr buffer, nint bufferLength, out nint actualNameBufferLength);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_GetExtendedAttributeValue(string path, string name, IntPtr buffer, nint bufferLength, out nint actualNameBufferLength);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_SetExtendedAttributeValue(string path, string name, IntPtr buffer, nint bufferLength, XAttrFlags flags);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_RemoveExtendedAttribute(string path, string name);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_GetFileSystemStats(ref ApiFsStatInfo info);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_CopyFileRange(ref ApiFsoInfo fi_in, ulong offset_in, ref ApiFsoInfo fi_out, ulong offset_out, ulong size, int flags, ref ulong bytesWritten);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_Access(string path, ApiFileAccessMode mode);

        // Global init/termination
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult Initialize();
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult ConfigureLogger(LoggerNativeCallback? globalLoggerCallback = default, ApiLogLevel level = ApiLogLevel.Info);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult Finalize();

        // Volume init/termination
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult CreateVolume(out IntPtr handle, FuseFlags flags, uint uid, uint gid);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult ConfigureVolumeLogger(IntPtr handle, LoggerNativeCallback? volumeLoggerCallback = default, ApiLogLevel level = ApiLogLevel.Info);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult BindVolumeApi(IntPtr handle, string mountPath, ref Fuse_HighLevelCallbacks callbacks);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult PumpVolumeEvents(IntPtr handle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult TerminateVolumeEventPump(IntPtr m_NativeHandle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult UnmountVolume(IntPtr m_NativeHandle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult FinalizeVolume(IntPtr handle);

        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult CreateLowLevelVolume(FuseFlags flags, LoggerNativeCallback? volumeLoggerCallback, uint uid, uint gid, ApiLogLevel level, out IntPtr handle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult BindLowLevelVolumeApi(IntPtr handle, string mountPath, ref Fuse_LowLevelCallbacks callbacks);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult PumpLowLevelVolumeEvents(IntPtr handle, uint maxIdleThreads, uint maxThreads, int cloneFd);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult TerminateLowLevelVolumeEventPump(IntPtr m_NativeHandle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult UnmountLowLevelVolume(IntPtr m_NativeHandle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult FinalizeLowLevelVolume(IntPtr handle);
        [DllImport("WW.VV.Fuse.Interop", CallingConvention = CallingConvention.Cdecl, SetLastError = true)]
        public static extern ApiResult ReportStats(IntPtr handle);

        /// <summary>
        /// Stat info used for Fuse's GetAttr.
        /// </summary>
        public struct Fuse_HighLevelCallbacks
        {
            public Fuse_getattrImpl GetAttributes;
            public Fuse_openImpl Open;
            public Fuse_CreateCallback Create;
            public Fuse_readImpl Read;
            public Fuse_WriteCallback Write;
            public Fuse_ReadDirCallback ReadDir;
            public Fuse_TruncateCallback Truncate;
            public Fuse_MkDirCallback MkDir;
            public Fuse_UnlinkCallback Unlink;
            public Fuse_ReleaseCallback Release;
            public Fuse_ChangeOwnerCallback ChangeOwner;
            public Fuse_ChmodCallback Chmod;
            public Fuse_UTimeNsCallback UTimeNs;
            public Fuse_RmDir RmDir;
            public Fuse_OpenDir OpenDir;
            public Fuse_Rename Rename;
            public Fuse_GetExtendedAttributeNames GetExtendedAttributeNames;
            public Fuse_GetExtendedAttributeValue GetExtendedAttributeValue;
            public Fuse_SetExtendedAttributeValue SetExtendedAttributeValue;
            public Fuse_RemoveExtendedAttribute RemoveExtendedAttribute;
            public Fuse_GetFileSystemStats GetFileSystemStats;
            public Fuse_CopyFileRange CopyFileRange;
            public Fuse_Access Access;
        }

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Lookup(IntPtr request, ulong parentNodeID, string name, ref ApiFsoStatInfo stat);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteLookupRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoStatInfo stat);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_GetAttributes(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ref ApiFsoStatInfo stat);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteGetAttributesRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoStatInfo stat);
        
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_SetAttributes(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ref ApiFsoStatInfo stat, SetAttributeFlags attributeFlags);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteSetAttributesRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoStatInfo stat);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Open(IntPtr request, ulong nodeID, uint flags, ref ApiFsoOpenResponse response);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteOpenRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoOpenResponse response);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Read(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ulong offset, uint bytesToRead, ref ApiFsoReadResponse response);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteReadRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoReadResponse response);

        // Note: `ApiFsoReadResponse` is the same as `ApiFsoReadDirResponse` on native side at the moment
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_ReadDir(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ulong offset, uint maxBytesToReturn, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteReadDirRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoReadResponse response);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_SetExtendedAttribute(IntPtr request, ulong nodeID, string name, IntPtr value, ulong valueLength, int flags);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteSetExtendedAttributeRequest(IntPtr handle, IntPtr request, IoResult result);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_GetExtendedAttribute(IntPtr request, ulong nodeID, string name, ulong maximumSizeToReturn, ref ApiFsoGetExtendedAttributeResponse response);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteGetExtendedAttributeRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoGetExtendedAttributeResponse response);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_RemoveExtendedAttribute(IntPtr request, ulong nodeID, string name);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteRemoveExtendedAttributeRequest(IntPtr handle, IntPtr request, IoResult result);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Forget(ulong nodeID, ulong count);
       
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Release(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo);

        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteReleaseRequest(IntPtr handle, IntPtr request, IoResult result);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_MkDir(IntPtr request, ulong parentNodeID, string name, ApiFileAccessMode mode, ref ApiFsoStatInfo stat);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteMkDirRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoStatInfo stat);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Unlink(IntPtr request, ulong parentNodeID, string name);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial ApiResult Fuse_LowLevel_CompleteGenericRequest(IntPtr handle, IntPtr request, IoResult result);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Rename(IntPtr request, ulong nodeID, string name, ulong newParentNodeID, string newName, ApiRenameFlags flags);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Write(IntPtr request, ulong nodeID, IntPtr buf, nint size, nint off, ref ApiFsoInfo fsoInfo, ref nint bytesWritten);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial IoResult Fuse_LowLevel_CompleteWriteRequest(IntPtr handle, IntPtr request, IoResult result, nint bytesWritten);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Flush(IntPtr request, ref ApiFsoInfo fsoInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_StatFs(IntPtr request, ref ApiFsStatInfo fsInfo);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial IoResult Fuse_LowLevel_CompleteStatFSRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsStatInfo fsInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_ListXAttributes(IntPtr request, nint nodeID, uint maximumLength, ref ApiFsoGetExtendedAttributeResponse fsInfo);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial IoResult Fuse_LowLevel_CompleteListXAttributesRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoGetExtendedAttributeResponse fsInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Create(IntPtr request, ulong nodeID, string name, ApiFileAccessMode mode, uint flags, ref ApiFsoCreateResponse fsInfo);
        [LibraryImport("WW.VV.Fuse.Interop", SetLastError = true)]
        [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
        internal static partial IoResult Fuse_LowLevel_CompleteCreateRequest(IntPtr handle, IntPtr request, IoResult result, ref ApiFsoCreateResponse fsInfo);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate IoResult Fuse_LowLevel_Access(nint request, nint nodeID, ApiFileAccessMode mode);

        public struct Fuse_LowLevelCallbacks
        {
            public Fuse_LowLevel_Lookup Lookup;
            public Fuse_LowLevel_GetAttributes GetAttributes;
            public Fuse_LowLevel_SetAttributes SetAttributes;
            public Fuse_LowLevel_Open Open;
            public Fuse_LowLevel_Read Read;
            public Fuse_LowLevel_ReadDir ReadDir;
            public Fuse_LowLevel_ReadDir ReadDirPlus;
            public Fuse_LowLevel_SetExtendedAttribute SetExtendedAttribute;
            public Fuse_LowLevel_GetExtendedAttribute GetExtendedAttribute;
            public Fuse_LowLevel_RemoveExtendedAttribute RemoveExtendedAttribute;
            public Fuse_LowLevel_Forget Forget;
            public Fuse_LowLevel_Release Release;
            public Fuse_LowLevel_MkDir MkDir;
            public Fuse_LowLevel_Unlink Unlink;
            public Fuse_LowLevel_Rename Rename;
            public Fuse_LowLevel_Write Write;
            public Fuse_LowLevel_Flush Flush;
            public Fuse_LowLevel_StatFs StatFS;
            public Fuse_LowLevel_ListXAttributes ListXAttributes;
            public Fuse_LowLevel_Create Create;
            public Fuse_CopyFileRange CopyFileRange;
            public Fuse_LowLevel_Access Access;
        }

        public struct ApiFsoOpenResponse
        {
            public ulong Handle;

            public uint DirectIO;
            public uint KeepCache;
            public uint CacheReadDir;
            public uint NonSeekable;
            public uint NoFlush;
            public uint ParallelDirectWrites;
        };

        public struct ApiFsoCreateResponse
        {
            public ApiFsoOpenResponse Open;
            public ApiFsoStatInfo Info;
        };

        public struct ApiFsoGetExtendedAttributeResponse
        {
            public ulong RequestedSize;
            public IntPtr Buffer;
            public ulong ActualAttributeSize;
        };

        public struct ApiFsoReadResponse
        {
            public IntPtr Buffer;
            public uint ActualContentLength;
        };

        [DllImport("libc", EntryPoint = "getuid")]
        public static extern uint GetUid();

        [DllImport("libc", EntryPoint = "getgid")]
        public static extern uint GetGid();
    }
}