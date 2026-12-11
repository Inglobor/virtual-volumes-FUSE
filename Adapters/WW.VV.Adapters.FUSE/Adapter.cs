using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Logging.Abstractions;

using System;
using System.Diagnostics;
using System.Net.Mime;
using System.Text;

using WW.VV.Adapters.Common;
using WW.VV.Adapters.FUSE;
using WW.VV.Common;
using WW.VV.Common.Paths;
using WW.VV.Core;
using WW.VV.Core.APIs;

using static WW.VV.Adapters.FUSE.PInvoke;


namespace WW.VV.Adapters.FUSE
{
    // TODO: This is Linux/MacOS-only
    public partial class Adapter : WW.VV.Adapters.Common.AdapterBase
    {
#warning TODO: The wrapper should own the adapter, not the volume itself.
        protected IAdapterVolume m_Volume;

        #warning TODO: why is this needed here?
        protected IVolume m_Volume2 => m_Volume as IVolume;
        public IVolume Volume => m_Volume2;

        protected IObjectNameProvider m_ObjectNameProvider;

        protected ILogger m_Logger;

        protected Dictionary<uint, IVolumeObjectAccessor> m_AccessorLookup = new();
        protected uint m_NextAccessorId = 1;

        public void WaitForInit()
        {
            while (true)
            {
                int res = DbgTmpGetVolumeInformation(out string _);

                if (res == 0)
                {
                    return;
                }

                if (res == 995)
                {
                    Thread.Yield();
                }
                else
                {
                    System.Diagnostics.Debugger.Break();
                }
            }
        }

        protected int DbgTmpGetVolumeInformation(out string name)
        {
            //System.Text.StringBuilder nameBuf = new(256), fsNameBuf = new(256);
            //string rootName = m_ContentRoot + "\\";

            //if (NativeMethods.GetVolumeInformation(rootName, nameBuf, nameBuf.Capacity, out uint _, out _, out _, fsNameBuf, fsNameBuf.Capacity))
            //{
            //    name = nameBuf.ToString();

            //    return 0;
            //}

            name = "?";

            return 0; // Marshal.GetLastWin32Error();
        }

        protected readonly string m_ContentRoot;

        public string MountPath => m_ContentRoot;

        // TMP
        internal readonly PInvoke.LoggerNativeCallback _onTraceInst;
        public readonly IntPtr _onTraceFnPtr;

        protected static VoAccessFlags FuseAccessFlagsToVolumeAccessFlags(uint flags)
        {
            IoAccessFlags requestedAccess = (IoAccessFlags)flags & IoAccessFlags.O_ACCMODE;

            switch (requestedAccess)
            {
                case IoAccessFlags.O_RDONLY:
                    return VoAccessFlags.GenericRead;

                case IoAccessFlags.O_WRONLY:
                    return VoAccessFlags.GenericWrite;

                case IoAccessFlags.O_RDWR:
                    return VoAccessFlags.GenericWrite | VoAccessFlags.GenericRead;

                default:
                    return VoAccessFlags.Synchronize;
            }
        }

        protected IoResult m_ExtendedAttributeNotFound;

        public static Adapter ConstructAdapter(string contentRoot, IAdapterVolume volume, IObjectNameProvider objectNameProvider/*, object? tag = null*/, ILogger? logger, ILoggerFactory? factory)
        {
#warning TODO: This needs to be option-based
            return new LowLevelAdapter(contentRoot, volume, objectNameProvider, logger, factory);
            // return new HighLevelAdapter(contentRoot, volume, objectNameProvider, logger, factory);
        }

        protected Adapter(string contentRoot, IAdapterVolume volume, IObjectNameProvider objectNameProvider/*, object? tag = null*/, ILogger? logger, ILoggerFactory? factory)
        {
            System.Diagnostics.Debug.Assert(contentRoot != null);

            m_Logger = factory?.CreateLogger<Adapter>() ?? logger ?? NullLogger.Instance;

            m_ContentRoot = contentRoot;
            m_Volume = volume;
            m_Volume2.VolumeFailure += OnVolumeFailure;
            m_Volume2.ReportStats0 += ReportStats;

            m_ObjectNameProvider = objectNameProvider;

            _onTraceInst = new PInvoke.LoggerNativeCallback(HandleLog);
            _onTraceFnPtr = System.Runtime.InteropServices.Marshal.GetFunctionPointerForDelegate(_onTraceInst);

            m_Logger.LogInformation("FUSE Adapter: Initializing native...");

            PInvoke.ConfigureLogger(_onTraceInst, ApiLogLevel.Verbose);
            m_ExtendedAttributeNotFound = IoResult.ENODATA;

            if (OperatingSystem.IsMacOS())
            {
                m_ExtendedAttributeNotFound = IoResult.ENOATTR;
            }

            PrepareMountFolder();
        }

        protected void PrepareMountFolder()
        {
            bool removalFailed = true, doesNotExistPerException = false;

            try
            {
                Directory.Delete(m_ContentRoot, false);
                removalFailed = false;
            }
            catch (DirectoryNotFoundException)
            {
                doesNotExistPerException = true;
            }
            catch (IOException error)
            {
            }

            if (removalFailed && (doesNotExistPerException == false))
            {
                Process unmount = Process.Start("fusermount", $"-u {m_ContentRoot}");

                unmount.WaitForExit();

                if (unmount.ExitCode != 0 )
                {
                    // return;
                }
            }

            bool exists = false;

            try
            {
                exists = Directory.Exists(m_ContentRoot);
            }
            catch (IOException error)
            {
            }

            try
            {
                Directory.CreateDirectory(MountPath);
            }
            catch (IOException error)
            {
            }
        }

        protected void HandleLog(ApiLogLevel level, string message)
        {
            m_Logger.Log((LogLevel) level, message);
        }

        // FUSE infrastructure
        public ILogger? Logger => m_Logger;

        public void Dispose()
        {
            Dispose(true);
        }

        protected virtual void Dispose(bool disposing)
        {
            m_Volume2.ReportStats0 -= ReportStats;
            m_Volume2.VolumeFailure -= OnVolumeFailure;
            m_Volume2.Dispose();
            m_Volume = null!;
        }

        public WW.VV.Common.Configuration.Volume GetVolumeConfiguration()
        {
            return m_Volume.GetVolumeConfiguration();
        }

        public delegate void AdapterFailureDelegate(string message);
        public event AdapterFailureDelegate AdapterFailure;

        protected void OnVolumeFailure(string message)
        {
            AdapterFailure?.Invoke($"Inner volume failed: '{message}'");
        }

        protected void OnFsFailure(string message)
        {
            AdapterFailure?.Invoke($"Inner file system failed: '{message}'");
        }

        protected readonly Stack<IIoRequestContext> m_RequestContextCache = new(16);

        public delegate void FileSystemFailureDelegate(string message);

        public event FileSystemFailureDelegate FileSystemFailure;

        protected IIoRequestContext AcquireIoRequestContext()
        {
            lock (m_RequestContextCache)
            {
                if (m_RequestContextCache.Count > 0)
                {
                    return m_RequestContextCache.Pop();
                }
            }

            return m_Volume.CreateIRequestContext();
        }
        protected void ReleaseIoRequestContext(IIoRequestContext context)
        {
            context.Reset();

            lock (m_RequestContextCache)
            {
                m_RequestContextCache.Push(context);
            }
        }

        protected static int SystemErrorCodeToOSErrorCode0(SystemErrorCode errorCode)
        {
            return (int) SystemErrorCodeToOSErrorCode(errorCode);
        }
        protected static IoResult SystemErrorCodeToOSErrorCode(SystemErrorCode errorCode)
        {
            return (errorCode switch
            {
                SystemErrorCode.Success => IoResult.SUCCESS,
                SystemErrorCode.InvalidFunction => IoResult.EINVAL,
                SystemErrorCode.FileNotFound => IoResult.ENOENT,
                SystemErrorCode.PathNotFound => IoResult.ENOENT,
                SystemErrorCode.AccessDenied => IoResult.EACCES,
                //SystemErrorCode.InvalidHandle => STATUS_INVALID_HANDLE,
                //SystemErrorCode.WriteFault => unchecked((int)0x8007001D),
                SystemErrorCode.ReadFault => IoResult.EIO,
                SystemErrorCode.SharingViolation => IoResult.EACCES,
                SystemErrorCode.FileExists => IoResult.EEXIST,
                //SystemErrorCode.InvalidParameter => STATUS_INVALID_PARAMETER,
                SystemErrorCode.AlreadyExists => IoResult.EEXIST,
                //SystemErrorCode.NotSupported => STATUS_NOT_SUPPORTED,
                SystemErrorCode.DirectoryNotEmpty => IoResult.ENOTEMPTY,
                SystemErrorCode.HandleEOF => IoResult.SUCCESS,
                // SystemErrorCode.EndOfFile => IoResult.SUCCESS,
                _ => HandleUndefinedTranslation(errorCode),
            });
        }

        protected static IoResult HandleUndefinedTranslation(SystemErrorCode errorCode)
        {
            Debugger.Break();

            throw new NotImplementedException($"Error code '{errorCode}' has no translation to OS error code in place");
        }
        protected static ApiTimeInfo VolumeTimeToApiEpochTime(System.Runtime.InteropServices.ComTypes.FILETIME time)
        {
            ulong fileTime = time.ToUlongFileTime();
            DateTime time1 = DateTime.FromFileTimeUtc((long) fileTime);

            return VolumeTimeToApiEpochTime(time1);
        }

        protected ApiFsoStatInfo GetStatInfo(VolumeObjectAllInformation attributeData)
        {
            ApiFsoStatInfo stbuf = new();

            stbuf.DeviceID = 0;
            stbuf.OwningGroupID = attributeData.SecurityAttributes.GroupID;
            stbuf.OwningUserID = attributeData.SecurityAttributes.UserID;
            stbuf.INodeNumber = attributeData.Id;

            stbuf.LastAccessTime = VolumeTimeToApiEpochTime(attributeData.LastAccessTime);
            stbuf.LastModificationTime = VolumeTimeToApiEpochTime(attributeData.LastWriteTime);
            stbuf.LastStatusChangeTime = VolumeTimeToApiEpochTime(attributeData.CreationTime);      // TODO: Use LWT here maybe

            if ((attributeData.Attributes & ((uint)FileAttributes.Directory)) == (uint)FileAttributes.Directory)
            {
                // ???
                stbuf.StNLink = 2;
                // I don't track permissions atm
                // stbuf.StMode = (uint)IoAttributeFlags.S_IFDIR | (uint)IoPermissionFlags.S_755;
                stbuf.StMode = (uint) IoAttributeFlags.S_IFDIR | GetPosixPermissionFlags(attributeData.SecurityAttributes.TraditionalPermissions);
                stbuf.StSize = 0;

                // stbuf.StMode |= ((uint) (ApiFileAccessMode.S_IXUSR | ApiFileAccessMode.S_IXGRP | ApiFileAccessMode.S_IXOTH));
            }
            else
            {
                stbuf.StNLink = 1;
                // I don't track permissions atm
                // stbuf.StMode = (uint)IoAttributeFlags.S_IFREG | (uint)(ApiFileAccessMode.S_IWUSR | ApiFileAccessMode.S_IWGRP | ApiFileAccessMode.S_IWOTH | ApiFileAccessMode.S_IRUSR | ApiFileAccessMode.S_IRGRP | ApiFileAccessMode.S_IROTH);
                stbuf.StMode = (uint) IoAttributeFlags.S_IFREG | GetPosixPermissionFlags(attributeData.SecurityAttributes.TraditionalPermissions);
                stbuf.StSize = attributeData.FileSize;
                stbuf.BlockSize = attributeData.AllocationSize;
                stbuf.BlockCount = attributeData.AllocationSize / 512;  // TODO...

                //if ((attributeData.Attributes & (uint) ExtendedFileAttributes.Executable) == (uint) ExtendedFileAttributes.Executable)
                //{
                //    stbuf.StMode |= ((uint) (ApiFileAccessMode.S_IXUSR | ApiFileAccessMode.S_IXGRP | ApiFileAccessMode.S_IXOTH));
                //}
            }

            //if ((attributeData.Attributes & ((uint)FileAttributes.ReadOnly)) == (uint)FileAttributes.ReadOnly)
            //{
            //    stbuf.StMode = stbuf.StMode & ((uint)~(ApiFileAccessMode.S_IWUSR | ApiFileAccessMode.S_IWGRP | ApiFileAccessMode.S_IWOTH));
            //}

            return stbuf;
        }

        protected static ApiTimeInfo VolumeTimeToApiEpochTime(DateTime time1)
        {
            TimeSpan sourceTime = time1.Subtract(DateTime.UnixEpoch);

            return new ApiTimeInfo() { Mode = TimeUpdateMode.UseTs, Seconds = (ulong)sourceTime.TotalSeconds, NanoSeconds = (ulong)sourceTime.Nanoseconds };
        }

        protected static uint GetPosixPermissionFlags(PosixPermissions permissionFlags)
        {
            if ((permissionFlags & ~PosixPermissions.Valid) == 0)
            {
                return (uint) PosixPermissions.AllAccess;
            }

            return (uint) (permissionFlags & ~PosixPermissions.Valid);
        }

        protected IoResult GetAttributesFromHandle(ref ApiFsoStatInfo stbuf, ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint)fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                m_Logger.LogInformation("HandleCallback_GetAttr_Handle: getting info for handle {Handle}: content not found", (uint) fileInfo.ContextTag);

                return IoResult.ENOENT;
            }

            try
            {
                return GetAttributesFromAccessor(ref stbuf, ioRequestContext, accessor);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        protected IoResult GetAttributesFromAccessor(ref ApiFsoStatInfo stbuf, IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor)
        {
            VolumeObjectAllInformation attributeData = new();
            var getAttResult = accessor.GetAttributes(ref attributeData, ioRequestContext);

            if (getAttResult != SystemErrorCode.Success)
            {
                m_Logger.LogTrace("GetAttributesFromAccessor: {Path}: failed to get attributes: {Result}", accessor.Path, getAttResult);

                return SystemErrorCodeToOSErrorCode(getAttResult);
            }

            stbuf = GetStatInfo(attributeData);

            m_Logger.LogTrace("GetAttributesFromAccessor: {Path} (inode {Id}): {CreationTime} {LastAccessTime} {LastWriteTime}; {Group} {User} {Mode}; size: {Size}", accessor.Path, stbuf.INodeNumber, attributeData.CreationTime.ToDateTime(), attributeData.LastAccessTime.ToDateTime(), attributeData.LastWriteTime.ToDateTime(), stbuf.OwningGroupID, stbuf.OwningUserID, stbuf.StMode.ToString("x"), stbuf.StSize);

            return SystemErrorCodeToOSErrorCode(SystemErrorCode.Success);
        }
        
        protected static ApiFsoStatInfo GetStatInfo(VolumeObjectEnumInfo attributeData)
        {
            ApiFsoStatInfo stbuf = new();

            stbuf.DeviceID = 0;
            stbuf.OwningGroupID = attributeData.SecurityAttributes.GroupID;
            stbuf.OwningUserID = attributeData.SecurityAttributes.UserID;
            stbuf.INodeNumber = attributeData.Id;

            stbuf.LastAccessTime = VolumeTimeToApiEpochTime(attributeData.LastAccessTime);
            stbuf.LastModificationTime = VolumeTimeToApiEpochTime(attributeData.LastWriteTime);
            stbuf.LastStatusChangeTime = VolumeTimeToApiEpochTime(attributeData.CreationTime);      // TODO: Use LWT here maybe

            if ((attributeData.Attributes & ((uint) FileAttributes.Directory)) == (uint) FileAttributes.Directory)
            {
                // ???
                stbuf.StNLink = 2;
                // I don't track permissions atm
                // stbuf.StMode = (uint) IoAttributeFlags.S_IFDIR | (uint) IoPermissionFlags.S_755;
                stbuf.StMode = (uint) IoAttributeFlags.S_IFDIR | GetPosixPermissionFlags(attributeData.SecurityAttributes.TraditionalPermissions);
                stbuf.StSize = 0;

                // stbuf.StMode |= ((uint) (ApiFileAccessMode.S_IXUSR | ApiFileAccessMode.S_IXGRP | ApiFileAccessMode.S_IXOTH));
            }
            else
            {
                stbuf.StNLink = 1;
                // I don't track permissions atm
                // stbuf.StMode = (uint) IoAttributeFlags.S_IFREG | (uint) (ApiFileAccessMode.S_IWUSR | ApiFileAccessMode.S_IWGRP | ApiFileAccessMode.S_IWOTH | ApiFileAccessMode.S_IRUSR | ApiFileAccessMode.S_IRGRP | ApiFileAccessMode.S_IROTH);
                stbuf.StMode = (uint) IoAttributeFlags.S_IFREG | GetPosixPermissionFlags(attributeData.SecurityAttributes.TraditionalPermissions);

                stbuf.StSize = attributeData.Size;

                stbuf.BlockSize = attributeData.Size;
                stbuf.BlockCount = attributeData.Size / 4096;  // TODO...

                //if ((attributeData.Attributes & (uint) ExtendedFileAttributes.Executable) == (uint) ExtendedFileAttributes.Executable)
                //{
                //    stbuf.StMode |= ((uint) (ApiFileAccessMode.S_IXUSR | ApiFileAccessMode.S_IXGRP | ApiFileAccessMode.S_IXOTH));
                //}
            }

            //if ((attributeData.Attributes & ((uint) FileAttributes.ReadOnly)) == (uint) FileAttributes.ReadOnly)
            //{
            //    stbuf.StMode = stbuf.StMode & ((uint) ~(ApiFileAccessMode.S_IWUSR | ApiFileAccessMode.S_IWGRP | ApiFileAccessMode.S_IWOTH));
            //}

            return stbuf;
        }

        protected IoResult GetExtendedAttributeValueViaAccessor(IIoRequestContext context, IVolumeObjectAccessor accessor, string name, nint buffer, nint bufferLength, ref nint actualNameBufferLength)
        {
            VV.Common.Paths.ObjectName attributeName = m_Volume.GetObjectName(name);

            while (true)
            {
                SystemErrorCode res2 = accessor.GetExtendedAttributeAccessor(context, attributeName, ExtendedAttributeAccessMode.Read, true, out IExtendedAttributeAccessorMaterializer? materializer);

                if (res2 != SystemErrorCode.Success)
                {
                    if (res2 == SystemErrorCode.FileNotFound)
                    {
                        return m_ExtendedAttributeNotFound;
                    }

                    return SystemErrorCodeToOSErrorCode(res2);
                }

                if (materializer == null)
                {
                    // TODO: This is internal error, log it etc.
                    return IoResult.EINVAL;
                }

                try
                {
                    if (materializer.Wait() == false)
                    {
                        // Materialization failed, re-query
                        continue;
                    }

                    // TODO: Wait should perhaps return the accessor directly and indicate the success that way.
                    IExtendedAttributeAccessor? eaAccessor = materializer.Accessor;

                    if (eaAccessor == null)
                    {
                        // TODO: This is internal error, log it etc.
                        return IoResult.EINVAL;
                    }

                    try
                    {
                        SystemErrorCode lQueryResult = eaAccessor.GetLength(context, out ulong eaValueLength);

                        if (lQueryResult != SystemErrorCode.Success)
                        {
                            return SystemErrorCodeToOSErrorCode(lQueryResult);
                        }

                        if (bufferLength == 0)
                        {
                            actualNameBufferLength = (nint) eaValueLength;

                            return IoResult.SUCCESS;
                        }

                        if (eaValueLength > (ulong) bufferLength)
                        {
                            return IoResult.ERANGE;
                        }

                        SystemErrorCode eaQueryResult = eaAccessor.Read(context, buffer, (ulong) bufferLength, out ulong bytesRead);

                        actualNameBufferLength = (nint) bytesRead;

                        return SystemErrorCodeToOSErrorCode(eaQueryResult);
                    }
                    finally
                    {
                        eaAccessor.Release();
                    }
                }
                finally
                {
                    materializer.Destroy(context);
                }
            }
        }
        
        protected IoResult SetExtendedAttributeValueViaAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, string name, nint buffer, nint bufferLength, XAttrFlags flags)
        {
            VV.Common.Paths.ObjectName oname = m_Volume.GetObjectName(name);
            bool replacingExisting = ((flags & XAttrFlags.XATTR_REPLACE) == XAttrFlags.XATTR_REPLACE);
            bool requiringNew = ((flags & XAttrFlags.XATTR_CREATE) == XAttrFlags.XATTR_CREATE);

            while (true)
            {
                SystemErrorCode res2 = accessor.GetExtendedAttributeAccessor(ioRequestContext, oname, ExtendedAttributeAccessMode.Write, replacingExisting, out IExtendedAttributeAccessorMaterializer? materializer);

                if (res2 != SystemErrorCode.Success)
                {
                    if (res2 == SystemErrorCode.FileNotFound)
                    {
                        // Replacing and not found, yield "no data"
                        return IoResult.ENODATA;
                    }

                    return SystemErrorCodeToOSErrorCode(res2);
                }

                if (materializer == null)
                {
                    // TODO: This is internal error, log it etc.
                    return IoResult.EINVAL;
                }

                try
                {
                    if (materializer.Wait() == false)
                    {
                        // Materialization failed, re-query
                        continue;
                    }

                    if (requiringNew && (materializer.CreatedNew == false))
                    {
                        return IoResult.EEXIST;
                    }

                    // I have an accessor which is now materialized and matches conditions, let's set the value
                    if (materializer.Accessor == null)
                    {
                        // TODO: Internal error
                        return IoResult.EINVAL;
                    }

                    try
                    {
                        SystemErrorCode res3 = materializer.Accessor.Write(ioRequestContext, buffer, (ulong) bufferLength);

                        return SystemErrorCodeToOSErrorCode(res3);
                    }
                    finally
                    {
                        materializer.Accessor.Release();
                    }
                }
                finally
                {
                    materializer.Destroy(ioRequestContext);
                }
            }
        }

        protected IoResult RemoveExtendedAttributeViaAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, string name)
        {
            VV.Common.Paths.ObjectName oname = m_Volume.GetObjectName(name);

            while (true)
            {
                SystemErrorCode res2 = accessor.GetExtendedAttributeAccessor(ioRequestContext, oname, ExtendedAttributeAccessMode.Write, true, out IExtendedAttributeAccessorMaterializer? materializer);

                if (res2 != SystemErrorCode.Success)
                {
                    if (res2 == SystemErrorCode.FileNotFound)
                    {
                        // Removing and not found, yield "no data"
                        return IoResult.ENODATA;
                    }

                    return SystemErrorCodeToOSErrorCode(res2);
                }

                if (materializer == null)
                {
                    // TODO: This is internal error, log it etc.
                    return IoResult.EINVAL;
                }

                try
                {
                    if (materializer.Wait() == false)
                    {
                        // Materialization failed, re-query
                        continue;
                    }

                    // I have an accessor which is now materialized and matches conditions, let's do the removal
                    if (materializer.Accessor == null)
                    {
                        // TODO: Internal error
                        return IoResult.EINVAL;
                    }

                    try
                    {
                        SystemErrorCode res3 = materializer.Accessor.Delete(ioRequestContext);

                        return SystemErrorCodeToOSErrorCode(res3);
                    }
                    finally
                    {
                        materializer.Accessor.Release();
                    }
                }
                finally
                {
                    materializer.Destroy(ioRequestContext);
                }
            }
        }

        protected IoResult HandleOpenViaAccessor(IVolumeObjectAccessor accessor, VOAQueryResult result, out uint handle)
        {
            lock (m_AccessorLookup)
            {
                handle = m_NextAccessorId++;
                m_AccessorLookup[handle] = accessor;
            }

            return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
        }
        
        protected IoResult HandleOpenViaAccessor(IVolumeObjectAccessor accessor, ref ApiFsoInfo fileInfo, VOAQueryResult result)
        {
            IoResult res = HandleOpenViaAccessor(accessor, result, out uint handle);

            fileInfo.ContextTag = handle;

            return res;
        }

        protected static VoCreationDispositionX GetDispositionFromFuseFlags(uint flags)
        {
            bool create = (((FuseOpenFlags) flags & FuseOpenFlags.O_CREAT) == FuseOpenFlags.O_CREAT);
            bool truncate = (((FuseOpenFlags) flags & FuseOpenFlags.O_TRUNC) == FuseOpenFlags.O_TRUNC);
            bool exclusive = (((FuseOpenFlags) flags & FuseOpenFlags.O_EXCL) == FuseOpenFlags.O_EXCL);

            if (create)
            {
                if (exclusive)
                {
                    // Create new file, fail if file exists already
                    return VoCreationDispositionX.CreateNew;
                }

                if (truncate)
                {
                    // Open existing file and truncate it OR create new file
                    return VoCreationDispositionX.CreateAlways;
                }

                // Open existing file OR create new file if it does not exist
                return VoCreationDispositionX.OpenAlways;
            }

            if (truncate)
            {
                // Open existing file and truncate it
                return VoCreationDispositionX.TruncateExisting;
            }

            return VoCreationDispositionX.OpenExisting;
        }

        protected IoResult ReleaseHandle(ref ApiFsoInfo fileInfo)
        {
            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                Debug.Assert(fileInfo.Valid);

                IVolumeObjectAccessor? accessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
                    m_AccessorLookup.Remove((uint) fileInfo.ContextTag);
                }

                if (accessor == null)
                {
                    return IoResult.ENOENT;
                }

                accessor.Release(ioRequestContext);

                return SystemErrorCodeToOSErrorCode(SystemErrorCode.Success);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        protected static DateTime ApiTimeToSetTime(ref ApiTimeInfo time)
        {
            switch (time.Mode)
            {
                case TimeUpdateMode.UseTs:
                    return DateTime.UnixEpoch.AddSeconds(time.Seconds).AddTicks((long) (time.NanoSeconds / 100));

                case TimeUpdateMode.Current:
                    return DateTime.UtcNow;

                case TimeUpdateMode.Omit:
                default:
                    return DateTime.MinValue;
            }
        }

        public IoResult HandleCallback_GetFileSystemStats(ref ApiFsStatInfo info)
        {
            m_Logger.LogTrace("HandleCallback_GetFileSystemStats");
 
            info.BlockSize = 4096;
            info.FragmentSize = 4096;
            info.TotalBlocks = 1024 * 1024 * 1024;
            info.FreeBlocks = 1024 * 1024 * 1024;
            info.FreeBlocksForUnpriviledgedUser = 1024 * 1024 * 1024;
            info.TotalInodes = 1024 * 1024 * 1024;
            info.FreeInodes = 1024 * 1024 * 1024;
            info.FreeInodesForUnpriviledgedUser = 1024 * 1024 * 1024;
            info.FileSystemId = 0;
            info.MaximumNameLength = 65536;
            // info.MountFlags = FsMountFlags.ST_NOSUID | FsMountFlags.ST_NOATIME | FsMountFlags.ST_NODIRATIME;
            info.MountFlags = FsMountFlags.ST_NOATIME | FsMountFlags.ST_NODIRATIME;

            return IoResult.SUCCESS;
        }

        protected IoResult HandleCallback_CopyFileRange(ref ApiFsoInfo fi_in, ulong sourceOffset, ref ApiFsoInfo fi_out, ulong targetOffset, ulong bytesToCopy, int flags, ref ulong bytesCopied)
        {
            m_Logger.LogTrace("HandleCallback_CopyFileRange");

            if ((fi_in.Valid == false) || (fi_out.Valid == false))
            {
                m_Logger.LogError("HandleCallback_CopyFileRange: invoked with invalid file descriptors");

                return IoResult.ENOSYS;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                IVolumeObjectAccessor? sourceAccessor, targetAccessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint)fi_in.ContextTag, out sourceAccessor);
                    m_AccessorLookup.TryGetValue((uint)fi_out.ContextTag, out targetAccessor);
                }

                if ((sourceAccessor == null) || (targetAccessor == null))
                {
                    m_Logger.LogError("HandleCallback_CopyFileRange: source or target file accessor not found");

                    return IoResult.ENOSYS;
                }

                // TODO: Note that the IO here could be concurrent/asynchronous
                bytesCopied = 0;

                BufferAdapter intermediateBuffer = new(ioRequestContext.ScratchSpace);

                while (bytesCopied < bytesToCopy)
                {
                    uint currentBytesToCopy = (uint) Math.Min(Math.Min(bytesToCopy - bytesCopied, (ulong) ioRequestContext.ScratchSpace.Length), 1024 * 1024);

                    SystemErrorCode readResult = sourceAccessor.Read(sourceOffset + bytesCopied, ref intermediateBuffer, currentBytesToCopy, out uint currentBytesRead, ioRequestContext);

                    if ((readResult != SystemErrorCode.Success) && (readResult != SystemErrorCode.HandleEOF))
                    {
                        m_Logger.LogError("HandleCallback_CopyFileRange: source read at offset '{Offset}' failed with result '{Result}'", sourceOffset + bytesCopied, readResult);

                        return SystemErrorCodeToOSErrorCode(readResult);
                    }

                    if (currentBytesRead > 0)
                    {
                        SystemErrorCode writeResult = targetAccessor.Write(false, false, targetOffset + bytesCopied, ref intermediateBuffer, currentBytesRead, out uint currentBytesWritten, ioRequestContext);

                        if (writeResult != SystemErrorCode.Success)
                        {
                            m_Logger.LogError("HandleCallback_CopyFileRange: target write at offset '{Offset}' failed with result '{Result}'", targetOffset + bytesCopied, writeResult);

                            return SystemErrorCodeToOSErrorCode(writeResult);
                        }

                        bytesCopied += currentBytesWritten;

                        if (currentBytesRead != currentBytesWritten)
                        {
                            m_Logger.LogError("HandleCallback_CopyFileRange: target write at offset '{Offset}' did not write expected number of bytes ('{Expected}' expected, '{Written}' written)", targetOffset + bytesCopied, currentBytesRead, currentBytesWritten);

                            return SystemErrorCodeToOSErrorCode(SystemErrorCode.WriteFault);
                        }
                    }

                    if ((currentBytesRead < currentBytesToCopy) || (readResult == SystemErrorCode.HandleEOF))
                    {
                        break;
                    }
                }

                return IoResult.SUCCESS;
            }
            catch (Exception error)
            {
                m_Logger.LogError("HandleCallback_CopyFileRange: exception: {Message}", error.Message);
                m_Volume2.Fail($"HandleCallback_CopyFileRange: exception: {error}");

                // TODO: Return some internal error!
                return IoResult.ENOSYS;
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        public virtual void ReportStats()
        {
        }
    }
}