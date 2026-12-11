using Microsoft.Extensions.Logging;

using System;
using System.Diagnostics;
using System.Drawing;
using System.Net.Mime;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Xml.Linq;

using WW.VV.Adapters.Common;
using WW.VV.Adapters.FUSE;
using WW.VV.Common;
using WW.VV.Common.Paths;
using WW.VV.Core;
using WW.VV.Core.APIs;

using static WW.VV.Adapters.FUSE.PInvoke;

namespace WW.VV.Adapters.FUSE
{
    struct OpStats
    {
        public ulong m_Count_Access = 0;
        public ulong m_Count_Write = 0;
        public ulong m_Count_Lookup = 0;
        public ulong m_Count_Forget = 0;

        public OpStats()
        {
        }
    };

    partial class LowLevelAdapter : Adapter
    {
        private IntPtr m_NativeHandle;

        private Fuse_LowLevelCallbacks m_Callbacks = new();
        private const uint RootINodeID = 1;

        private bool m_DefaultAccess;

        private OpStats m_Stats;
        private OpStats m_LastStats;

        public LowLevelAdapter(string contentRoot, IAdapterVolume volume, IObjectNameProvider objectNameProvider/*, object? tag = null*/, ILogger? logger, ILoggerFactory? factory) :
            base(contentRoot, volume, objectNameProvider, logger, factory)
        {
            InitializeLookup();

            FuseFlags fuseFlags = FuseFlags.None;

            if (RuntimeInformation.IsOSPlatform(OSPlatform.Linux))
            {
                // Not supported on Mac nor on Linux?
                // fuseFlags |= FuseFlags.PerThreadDeviceDescriptor;
            }
            else
            {
            //     fuseFlags |= FuseFlags.DarwinThreadSafe;
            }

            //fuseFlags |= FuseFlags.WriteBack;
            //fuseFlags |= FuseFlags.ParallelDirOps;

            m_DefaultAccess = true;

            // fuseFlags |= FuseFlags.FuseLibDebug;
            fuseFlags |= FuseFlags.DefaultPermissions;
            // fuseFlags |= FuseFlags.AutoXAttr;

            // PInvoke.CreateLowLevelVolume(fuseFlags, _onTraceInst, PInvoke.GetUid(), PInvoke.GetGid(), ApiLogLevel.Verbose, out m_NativeHandle);
            PInvoke.CreateLowLevelVolume(fuseFlags, _onTraceInst, PInvoke.GetUid(), PInvoke.GetGid(), ApiLogLevel.Info, out m_NativeHandle);

            m_Logger.LogInformation("FUSE Adapter: Native initialized, binding API...");

            m_Callbacks.Lookup = Fuse_LowLevel_Lookup;
            m_Callbacks.GetAttributes = Fuse_LowLevel_GetAttributes;
            m_Callbacks.SetAttributes = Fuse_LowLevel_SetAttributes;
            m_Callbacks.Open = Fuse_LowLevel_Open;
            m_Callbacks.Read = Fuse_LowLevel_Read;
            m_Callbacks.ReadDir = Fuse_LowLevel_ReadDir;
            m_Callbacks.ReadDirPlus = HandleReadDirPlus;
            m_Callbacks.SetExtendedAttribute = HandleSetExtendedAttribute;
            m_Callbacks.GetExtendedAttribute = HandleGetExtendedAttribute;
            m_Callbacks.RemoveExtendedAttribute = HandleRemoveExtendedAttribute;
            m_Callbacks.Forget = HandleForget;
            m_Callbacks.Release = HandleRelease;
            m_Callbacks.MkDir = HandleMkDir;
            m_Callbacks.Unlink = HandleUnlink;
            m_Callbacks.Rename = HandleRename;
            m_Callbacks.Write = HandleWrite;
            m_Callbacks.Flush = HandleFlush;
            m_Callbacks.StatFS = HandleStatFS;
            m_Callbacks.ListXAttributes = HandleListExtendedAttributes;
            m_Callbacks.Create = HandleCreate;
            m_Callbacks.CopyFileRange = HandleCallback_CopyFileRange;
            m_Callbacks.Access = HandleAccess;

            ApiResult result = PInvoke.BindLowLevelVolumeApi(m_NativeHandle, this.MountPath, ref m_Callbacks);

            if (result != ApiResult.Success)
            {
                throw new InvalidOperationException();
            }

            m_Logger.LogInformation("FUSE Adapter: API bound.");

            m_EventPumpThread = new Thread(EventPumpProc);
            m_EventPumpThread.Name = "FUSE event pump thread";
            m_EventPumpThread.Start();
        }

        private void EventPumpProc()
        {
            // TODO: Try clone FD!
            PInvoke.PumpLowLevelVolumeEvents(m_NativeHandle, 32, 64, 0);
        }

        private Thread? m_EventPumpThread;

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
            }

            PInvoke.TerminateLowLevelVolumeEventPump(m_NativeHandle);

            Task dummyIO = Task.Run(() =>
            {
                try
                {
                    bool e = File.Exists(m_ContentRoot + "/x");

                    Console.WriteLine($"{e}");
                }
                catch (Exception err)
                {
                    Console.WriteLine(err.Message);
                }
            });

            m_EventPumpThread?.Join();
            PInvoke.UnmountLowLevelVolume(m_NativeHandle);

            dummyIO.Wait();

            PInvoke.FinalizeLowLevelVolume(m_NativeHandle);
            m_NativeHandle = default;

            base.Dispose(disposing);
        }

        class LookupContext
        {
            public ulong INodeID { get; init; }
            public CanonicObjectName Name => m_Source?.Name ?? CanonicObjectName.Empty;
            public LookupContext? Parent => m_Parent;

            private long m_RefCount;
            private readonly LookupContext? m_Parent;
            private readonly INamedObject? m_Source;

            public LookupContext(ulong nodeID, INamedObject source, LookupContext parent) :
                this(nodeID)
            {
                m_Parent = parent;
                m_Source =  source;
            }

            private LookupContext(ulong nodeID)
            {
                INodeID = nodeID;
            }

            internal void AddRef()
            {
                Interlocked.Increment(ref m_RefCount);
            }

            internal long GetRefs()
            {
                return Interlocked.Read(ref m_RefCount);
            }

            internal long ReleaseRef()
            {
                return Interlocked.Decrement(ref m_RefCount);
            }

            internal long ReleaseRefs(long count)
            {
                return Interlocked.Add(ref m_RefCount, -1 * count);
            }

            internal static LookupContext CreateRoot()
            {
                LookupContext context = new(RootINodeID);

                return context;
            }

            internal void GetPath(IIoRequestContext context, ref CanonicObjectPathBuilder builder)
            {
                m_Parent?.GetPath(context, ref builder);

                if (Name != CanonicObjectName.Empty)
                {
                    builder.Append(context.CanonicObjectNameCache, Name);
                }
            }

            internal CanonicObjectPath? GetPath(IIoRequestContext context)
            {
                CanonicObjectPathBuilder builder = new();

                GetPath(context, ref builder);

                return builder.ToCanonicObjectPath();
            }
        }

        /// <summary>
        /// Lookup for inodeID -> path
        /// </summary>
        /// <remarks>
        /// Invariant: `AddRef` can only be called while holding lock to the lookup.
        /// </remarks>
        private readonly Dictionary<ulong, LookupContext> m_Lookup = [];
        private readonly Lock m_LookupLock = new();

        private void InitializeLookup()
        {
            LookupContext root = LookupContext.CreateRoot();

            root.AddRef();

            m_Lookup[root.INodeID] = root;
        }

        private IoResult Fuse_LowLevel_Lookup(IntPtr request, ulong parentNodeID, string name, ref ApiFsoStatInfo stbuf)
        {
            m_Stats.m_Count_Lookup++;

            m_Logger.LogTrace("Lookup: {ParentINode}: {Name}", parentNodeID, name);

            // Establish full object path to query
            var ioRequestContext = AcquireIoRequestContext();

            try
            {
#warning TODO: Memory profile of this thing is horrible
                LookupContext? parentContext;
                CanonicObjectName objectName = m_ObjectNameProvider.GetCanonicName(name, ioRequestContext.CanonicObjectNameCache);

                lock (m_LookupLock)
                {
                    if (m_Lookup.TryGetValue(parentNodeID, out parentContext) == false)
                    {
                        return IoResult.ENOENT;
                    }

                    parentContext.AddRef();
                }

                CanonicObjectPathBuilder builder = new();

                parentContext.GetPath(ioRequestContext, ref builder);
                builder.Append(ioRequestContext, objectName);

                CanonicObjectPath? objectPath = builder.ToCanonicObjectPath(ioRequestContext.CanonicObjectNameCache);

                Debug.Assert(objectPath != null);

                try
                {
                    stbuf = default;

                    VOAQueryResult result = new();
                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(objectPath, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("Lookup: {Path}: getting info without handle; could not obtain accessor, result is {Result}", objectPath, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        IoResult ioresult = GetAttributesFromAccessor(ref stbuf, ioRequestContext, accessor);

                        if (ioresult == IoResult.SUCCESS)
                        {
                            m_Logger.LogTrace("Lookup: {Path} (parent node ID {NodeID}): got accessor with node ID {ChildNodeID}, result is {Result}", objectPath, parentNodeID, stbuf.INodeNumber, result.SystemErrorCode);

                            // Add it to the lookup
                            // TODO: From cache
                            LookupContext selfContext = new(stbuf.INodeNumber, accessor.Object, parentContext);

                            lock (m_LookupLock)
                            {
                                if (m_Lookup.TryAdd(selfContext.INodeID, selfContext))
                                {
                                    // One to self for this lookup, one for self to parent
                                    selfContext.AddRef();
                                    parentContext.AddRef();
                                }
                                else
                                {
                                    // One to existing entry for this lookup
                                    m_Lookup[selfContext.INodeID].AddRef();

                                    // TODO: Return allocs to cache
                                }
                            }
                        }
                        else
                        {
                            m_Logger.LogTrace("Lookup: {Path} (parent node ID {NodeID}): could not obtain accessor, result is {Result}", objectPath, parentNodeID, result.SystemErrorCode);
                        }

                        return ioresult;
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, parentContext);
                }
            }
            finally
            {
                // ioRequestContext.CanonicObjectNameCache.Release(objectPath);
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private void ReleaseLookupContext(IIoRequestContext context, LookupContext lookupContext)
        {
            LookupContext removalTarget = lookupContext;

            while (true)
            {
                ulong nodeID = removalTarget.INodeID;

                if (removalTarget.ReleaseRef() > 0)
                {
                    return;
                }

                LookupContext cacheableContext;

                lock (m_LookupLock)
                {
                    if ((m_Lookup.TryGetValue(nodeID, out LookupContext? target) == false) || (target.GetRefs() != 0))
                    {
                        return;
                    }

                    m_Lookup.Remove(nodeID);

                    Debug.Assert(target.Parent != null, "Root node should never be removed!");
                    removalTarget = target.Parent;
                    cacheableContext = target;
                }

#warning TODO: push `target` back to cache/context
            }
        }

        private IoResult Fuse_LowLevel_GetAttributes(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ref ApiFsoStatInfo stbuf)
        {
            m_Logger.LogTrace("GetAttributes: {Path}: {Valid}, {Tag}, {Flags}", nodeID, fsoInfo.Valid, fsoInfo.ContextTag, fsoInfo.Flags);

            if (fsoInfo.Valid)
            {
                return GetAttributesFromHandle(ref stbuf, ref fsoInfo);
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    stbuf = default;

                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);
                    VOAQueryResult result = new();
                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("GetAttributes: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return GetAttributesFromAccessor(ref stbuf, ioRequestContext, accessor);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult Fuse_LowLevel_SetAttributes(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ref ApiFsoStatInfo stbuf, SetAttributeFlags attributeFlags)
        {
            m_Logger.LogTrace("SetAttributes: {NodeID}: {Valid}, {Tag}, {Flags}", nodeID, fsoInfo.Valid, fsoInfo.ContextTag, fsoInfo.Flags);

            if (fsoInfo.Valid)
            {
                return SetAttributesFromHandle(ref fsoInfo, ref stbuf, attributeFlags);
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);
                    VOAQueryResult result = new();
                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes | VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("SetAttributes: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return SetAttributesFromAccessor(ioRequestContext, accessor, ref stbuf, attributeFlags);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private LookupContext? TryGetLookupContext(ulong nodeID)
        {
            lock (m_LookupLock)
            {
                if (m_Lookup.TryGetValue(nodeID, out LookupContext? objectContext) == false)
                {
                    return null;
                }

                objectContext.AddRef();

                return objectContext;
            }
        }

        private IoResult Fuse_LowLevel_Open(IntPtr request, ulong nodeID, uint flags, ref ApiFsoOpenResponse stat)
        {
            m_Logger.LogTrace("Open: {NodeID}: {Flags}", nodeID, flags.ToString("x"));

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    VoCreationDispositionX disposition = GetDispositionFromFuseFlags(flags);
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    var accessor = m_Volume.GetVolumeObjectAccessor(path, FuseAccessFlagsToVolumeAccessFlags(flags), VoShareModeX.Any, disposition, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("Open: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    IoResult res = HandleOpenViaAccessor(accessor, result, out uint handle);

                    stat.Handle = handle;

                    return res;
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult Fuse_LowLevel_Read(IntPtr request, ulong nodeID, ref ApiFsoInfo fileInfo, ulong offset, uint bytesToRead, ref ApiFsoReadResponse response)
        {
            m_Logger.LogTrace("Read: {NodeID}: {Offset}+{Length}", nodeID, offset, bytesToRead);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                if (bytesToRead > (ulong) ioRequestContext.ScratchSpace.Length)
                {
                    m_Logger.LogError("Read: size requested is too large");

                    return IoResult.ENOATTR;
                }

                //LookupContext? objectContext = GetINodeContext(nodeID);

                //if (objectContext == null)
                //{
                //    return IoResult.ENOENT;
                //}

                try
                {
                    if (fileInfo.Valid == false)
                    {
                        m_Logger.LogError("Read: attempting read on invalid handle");

                        return IoResult.ENOENT;
                    }

                    IVolumeObjectAccessor? accessor;

                    lock (m_AccessorLookup)
                    {
                        // TODO: I should "add ref"; I should not own the lock for _long_ here.
                        m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
                    }

                    if (accessor == null)
                    {
                        return IoResult.ENOENT;
                    }

                    response.Buffer = ioRequestContext.PinnedScratchSpace.AddrOfPinnedObject();

                    var bufferAdapter = new BufferAdapter(response.Buffer, ioRequestContext.ScratchSpace.Length);
                    SystemErrorCode result = accessor.Read((ulong) offset, ref bufferAdapter, (uint) bytesToRead, out uint bytesRead, ioRequestContext);

                    response.ActualContentLength = bytesRead;

#warning return value?
                    PInvoke.Fuse_LowLevel_CompleteReadRequest(m_NativeHandle, request, SystemErrorCodeToOSErrorCode(result), ref response);

                    return IoResult.COMPLETES_ASYNCHRONOUSLY;
                }
                finally
                {
                    // ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult Fuse_LowLevel_ReadDir(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ulong offset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response)
        {
            m_Logger.LogTrace("ReadDir: {NodeID}: {Offset} [{MaximumSize}]", nodeID, offset, bytesToRead);

            if (fsoInfo.Valid && fsoInfo.ContextTag != 0)
            {
                return ReadDirFromHandle(request, ref fsoInfo, offset, bytesToRead, filler, ref response);
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                if (bytesToRead > (ulong) ioRequestContext.ScratchSpace.Length)
                {
                    m_Logger.LogError("ReadDir: {Path}: size requested is too large ({Bytes} vs. {Capacity})", nodeID, bytesToRead, ioRequestContext.ScratchSpace.Length);

                    return IoResult.EINVAL;
                }

                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    var accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return ReadDirFromAccessor(ioRequestContext, accessor, request, ref fsoInfo, (nint) offset, bytesToRead, filler, ref response);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleReadDirPlus(IntPtr request, ulong nodeID, ref ApiFsoInfo fsoInfo, ulong offset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response)
        {
            m_Logger.LogTrace("ReadDirPlus: {NodeID}: {Offset} [{MaximumSize}]", nodeID, offset, bytesToRead);

            if (fsoInfo.Valid && fsoInfo.ContextTag != 0)
            {
                return ReadDirPlusFromHandle(request, ref fsoInfo, offset, bytesToRead, filler, ref response);
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                if (bytesToRead > (ulong) ioRequestContext.ScratchSpace.Length)
                {
                    m_Logger.LogError("ReadDirPlus: {Path}: size requested is too large ({Bytes} vs. {Capacity})", nodeID, bytesToRead, ioRequestContext.ScratchSpace.Length);

                    return IoResult.EINVAL;
                }

                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    var accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return ReadDirPlusFromAccessor(ioRequestContext, accessor, request, ref fsoInfo, (nint) offset, bytesToRead, filler, ref response, parent: objectContext);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult ReadDirFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, nint request, ref ApiFsoInfo fsoInfo, nint initialOffset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response)
        {
            // TODO: Use IORC
            List<VolumeObjectEnumInfo> infos = new();

            SystemErrorCode result = accessor.GetDirectoryEntries(infos, ioRequestContext);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': {Res}", accessor.Name, result);

            if (result != SystemErrorCode.Success)
            {
                return SystemErrorCodeToOSErrorCode(result);
            }

            infos.Sort(VolumeObjectEnumInfoNameComparer.Default);

            nint currentOffset = initialOffset;
            var enumTargets = infos.Skip((int) initialOffset);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': skipped {Skip}", accessor.Name, initialOffset);

            response = new();
            response.Buffer = ioRequestContext.PinnedScratchSpace.AddrOfPinnedObject();
            response.ActualContentLength = 0;

            nint bytesWritten = 0;
            nint maxBytesToWrite = Math.Min((int) bytesToRead, ioRequestContext.ScratchSpace.Length);

            foreach (var entry in enumTargets)
            {
                ApiFsoStatInfo info = GetStatInfo(entry);

                m_Logger.LogTrace("ReadDirFromAccessor: processing child '{Name}' (inode {Id})", entry.Name, info.INodeNumber);

                nint entrySize = 0;
                bool hasFreeSpace = filler(request, response.Buffer + bytesWritten, maxBytesToWrite - bytesWritten, entry.Name, ref info, 1 + currentOffset++, ref entrySize);

                if (hasFreeSpace == false)
                {
                    m_Logger.LogTrace("ReadDirFromAccessor: has free space: nope'");

                    break;
                }

                response.ActualContentLength += (uint) entrySize;
                bytesWritten += entrySize;
            }

#warning return value?
            PInvoke.Fuse_LowLevel_CompleteReadDirRequest(m_NativeHandle, request, IoResult.SUCCESS, ref response);

            return IoResult.COMPLETES_ASYNCHRONOUSLY;
        }

        private IoResult ReadDirPlusFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, nint request, ref ApiFsoInfo fsoInfo, nint initialOffset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response, LookupContext parent)
        {
#warning TODO: Implement the "plus" semantics
            // TODO: Use IORC
            List<VolumeObjectEnumInfo> infos = new();

            SystemErrorCode result = accessor.GetDirectoryEntries(infos, ioRequestContext);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': {Res}", accessor.Name, result);

            if (result != SystemErrorCode.Success)
            {
                return SystemErrorCodeToOSErrorCode(result);
            }

            infos.Sort(VolumeObjectEnumInfoNameComparer.Default);

            nint currentOffset = initialOffset;
            var enumTargets = infos.Skip((int) initialOffset);

            m_Logger.LogTrace("ReadDirFromAccessor: '{Name}': skipped {Skip}", accessor.Name, initialOffset);

            response = new();
            response.Buffer = ioRequestContext.PinnedScratchSpace.AddrOfPinnedObject();
            response.ActualContentLength = 0;

            nint bytesWritten = 0;
            int entriesAdded = 0;
            nint maxBytesToWrite = Math.Min((int) bytesToRead, ioRequestContext.ScratchSpace.Length);

            foreach (var entry in enumTargets)
            {
                ApiFsoStatInfo info = GetStatInfo(entry);

                m_Logger.LogTrace("ReadDirFromAccessor: processing child '{Name}' (inode {Id})", entry.Name, info.INodeNumber);

                nint entrySize = 0;
                bool hasFreeSpace = filler(request, response.Buffer + bytesWritten, maxBytesToWrite - bytesWritten, entry.Name, ref info, 1 + currentOffset++, ref entrySize);

                if (hasFreeSpace == false)
                {
                    m_Logger.LogTrace("ReadDirFromAccessor: has free space: nope'");

                    break;
                }

                entriesAdded++;
                response.ActualContentLength += (uint) entrySize;
                bytesWritten += entrySize;
            }

            lock (m_LookupLock)
            {
                int index = 0;

                foreach (var entry in enumTargets)
                {
                    if (index++ >= entriesAdded)
                    {
                        break;
                    }

                    // Don't add '.' and '..'
                    if (entry.Name == "." || entry.Name == "..")
                    {
                        continue;
                    }

                    if (m_Lookup.TryGetValue(entry.Id, out LookupContext? entryContext))
                    {
                        entryContext.AddRef();
                    }
                    else
                    {
                        m_Lookup[entry.Id] = entryContext = new LookupContext(entry.Id, entry.Object, parent);
                        // One ref to parent for this new child
                        parent.AddRef();
                        // One ref to self for this plus-lookup
                        entryContext.AddRef();
                    }
                }
            }

#warning return value?
            PInvoke.Fuse_LowLevel_CompleteReadDirRequest(m_NativeHandle, request, IoResult.SUCCESS, ref response);

            return IoResult.COMPLETES_ASYNCHRONOUSLY;
        }

        private IoResult ReadDirFromHandle(nint request, ref ApiFsoInfo fsoInfo, ulong offset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response)
        {
            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                Debug.Assert(fsoInfo.Valid);

                IVolumeObjectAccessor? accessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint) fsoInfo.ContextTag, out accessor);
                }

                if (accessor == null)
                {
                    return IoResult.ENOENT;
                }

                return ReadDirFromAccessor(ioRequestContext, accessor, request, ref fsoInfo, (nint) offset, bytesToRead, filler, ref response);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult ReadDirPlusFromHandle(nint request, ref ApiFsoInfo fsoInfo, ulong offset, uint bytesToRead, Fuse_LowLevel_FillDirectoryEntry filler, ref ApiFsoReadResponse response)
        {
            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                Debug.Assert(fsoInfo.Valid);

                IVolumeObjectAccessor? accessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint) fsoInfo.ContextTag, out accessor);
                }

                if (accessor == null)
                {
                    return IoResult.ENOENT;
                }

                LookupContext? objectContext = TryGetLookupContext(accessor.ObjectID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    return ReadDirPlusFromAccessor(ioRequestContext, accessor, request, ref fsoInfo, (nint) offset, bytesToRead, filler, ref response, objectContext);
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleSetExtendedAttribute(IntPtr request, ulong nodeID, string name, IntPtr valueBuffer, ulong valueBufferLength, int flags)
        {
            m_Logger.LogTrace("SetExtendedAttribute: {NodeID}: {Name} [{MaximumSize}]", nodeID, name, valueBufferLength);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadEA, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("SetExtendedAttribute: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return SetExtendedAttributeValueViaAccessor(ioRequestContext, accessor, name, valueBuffer, (nint) valueBufferLength, (XAttrFlags) flags);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleListExtendedAttributes(nint request, nint nodeID, uint maximumSizeToReturn, ref ApiFsoGetExtendedAttributeResponse response)
        {
            m_Logger.LogTrace("ListExtendedAttributes: {NodeID} [{MaximumSize}]", nodeID, maximumSizeToReturn);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext((ulong) nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("ListExtendedAttributes: {Path}: could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        if (maximumSizeToReturn > (ulong) ioRequestContext.ScratchSpace.Length)
                        {
                            m_Logger.LogError("ListExtendedAttributes: {Path}: size requested is too large", path);

                            return IoResult.ENOATTR;
                        }

                        response.Buffer = maximumSizeToReturn == 0 ? IntPtr.Zero : ioRequestContext.PinnedScratchSpace.AddrOfPinnedObject();
                        response.RequestedSize = maximumSizeToReturn;

                        List<string> eaNames = new();
                        SystemErrorCode eaQueryResult = accessor.GetExtendedAttributeNames(eaNames, ioRequestContext);

                        if (eaQueryResult != SystemErrorCode.Success)
                        {
                            return SystemErrorCodeToOSErrorCode(eaQueryResult);
                        }

                        // Compute EA name list length
                        int actualNameBufferLength = eaNames.Sum(ea => ea.Length + 1);

                        response.ActualAttributeSize = (ulong) actualNameBufferLength;

                        if (maximumSizeToReturn == 0)
                        {
                            return IoResult.SUCCESS;
                        }

                        if (actualNameBufferLength > maximumSizeToReturn)
                        {
                            return IoResult.ERANGE;
                        }

                        // Print those names to the buffer
                        IntPtr currentPtr = response.Buffer;

                        foreach (var ea in eaNames)
                        {
                            // TODO: Encoding??
                            Marshal.Copy(Encoding.ASCII.GetBytes(ea), 0, currentPtr, ea.Length);
                            currentPtr += ea.Length;
                            Marshal.Copy(new byte[] { 0 }, 0, currentPtr, 1);
                            currentPtr += 1;
                        }

#warning return value?
                        PInvoke.Fuse_LowLevel_CompleteListXAttributesRequest(m_NativeHandle, request, IoResult.SUCCESS, ref response);

                        return IoResult.COMPLETES_ASYNCHRONOUSLY;
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleGetExtendedAttribute(IntPtr request, ulong nodeID, string name, ulong maximumSizeToReturn, ref ApiFsoGetExtendedAttributeResponse response)
        {
            m_Logger.LogTrace("GetExtendedAttribute: {NodeID}: {Name} [{MaximumSize}]", nodeID, name, maximumSizeToReturn);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);

                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("GetExtendedAttribute: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        if (maximumSizeToReturn > (ulong) ioRequestContext.ScratchSpace.Length)
                        {
                            m_Logger.LogTrace("GetExtendedAttribute: {Path}: size requested is too large", path);

                            return IoResult.ENOATTR;
                        }

                        response.Buffer = maximumSizeToReturn == 0 ? IntPtr.Zero : ioRequestContext.PinnedScratchSpace.AddrOfPinnedObject();
                        response.RequestedSize = maximumSizeToReturn;

                        nint actualNameBufferLength = 0;
                        IoResult res = GetExtendedAttributeValueViaAccessor(ioRequestContext, accessor, name, response.Buffer, (nint) maximumSizeToReturn, ref actualNameBufferLength);

                        if (res != IoResult.SUCCESS)
                        {
                            m_Logger.LogTrace("GetExtendedAttribute: {Path}: {Name}: failed: {Result}", path, name, res);

                            return res;
                        }

                        response.ActualAttributeSize = (ulong) actualNameBufferLength;

#warning return value?
                        PInvoke.Fuse_LowLevel_CompleteGetExtendedAttributeRequest(m_NativeHandle, request, IoResult.SUCCESS, ref response);

                        return IoResult.COMPLETES_ASYNCHRONOUSLY;
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        private IoResult HandleRemoveExtendedAttribute(IntPtr request, ulong nodeID, string name)
        {
            m_Logger.LogTrace("RemoveExtendedAttribute: {NodeID}: {Name}", nodeID, name);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(nodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    VOAQueryResult result = new();
                    CanonicObjectPath? path = objectContext.GetPath(ioRequestContext);
                    IVolumeObjectAccessor? accessor = m_Volume.GetVolumeObjectAccessor(path, VoAccessFlags.ReadAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        m_Logger.LogTrace("RemoveExtendedAttribute: {Path}: getting info without handle; could not obtain accessor, result is {Result}", path, result.SystemErrorCode);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return RemoveExtendedAttributeViaAccessor(ioRequestContext, accessor, name);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleRelease(nint request, ulong nodeID, ref ApiFsoInfo fsoInfo)
        {
            m_Logger.LogTrace("Release: {INode}: {Valid}, {Tag}, {Flags}", nodeID, fsoInfo.Valid, fsoInfo.ContextTag, fsoInfo.Flags);

            if (fsoInfo.Valid == false)
            {
                m_Logger.LogError("Read: attempting Release on invalid handle");

                return IoResult.ENOENT;
            }

            // I could also use this in async manner if necessary, but release should never take _long_.
            // PInvoke.Fuse_LowLevel_CompleteReleaseRequest(m_NativeHandle, request, ..);

            return ReleaseHandle(ref fsoInfo);
        }

        private IoResult HandleForget(ulong nodeID, ulong count)
        {
            m_Stats.m_Count_Forget++;

            m_Logger.LogTrace("Forget: {INode}: {Count}", nodeID, count);

            ulong removalTarget = nodeID;
#warning TODO: Check!
            long removalCount = (long) count;
            bool notFound = false;

            while (true)
            {
                long finalCount;
                LookupContext cacheableContext;

                lock (m_LookupLock)
                {
                    if (m_Lookup.TryGetValue(removalTarget, out LookupContext? target) == false)
                    {
                        notFound = true;

                        break;
                    }

                    finalCount = target.ReleaseRefs(removalCount);

                    if (finalCount > 0)
                    {
                        break;
                    }

                    m_Lookup.Remove(removalTarget);

                    Debug.Assert(finalCount >= 0, "Ref count is corrupted!");
                    Debug.Assert(target.Parent != null, "Root node should never be removed!");

                    removalTarget = target.Parent.INodeID;
                    removalCount = 1;
                    cacheableContext = target;
                }

                if (finalCount < 0)
                {
                    m_Logger.LogError("Forget: while forgetting {NodeID}x{Count}: when forgetting {Target} (x{TargetCount}: final count dropped below 0 ~ {FinalCount}", nodeID, count, removalTarget, removalCount, finalCount);
                }
#warning TODO: push `target` back to cache/context
            }

            if (notFound)
            {
                m_Logger.LogError("Forget: while forgetting {NodeID}x{Count}: failed to find node {Target} (x{TargetCount}", nodeID, count, removalTarget, removalCount);
            }

            return IoResult.SUCCESS;
        }

        protected IoResult SetAttributesFromHandle(ref ApiFsoInfo fileInfo, ref ApiFsoStatInfo stbuf, SetAttributeFlags attributeFlags)
        {
            m_Logger.LogTrace("SetAttributesFromHandle");

            var ioRequestContext = AcquireIoRequestContext();

            Debug.Assert(fileInfo.Valid);

            IVolumeObjectAccessor? accessor;

            lock (m_AccessorLookup)
            {
                // TODO: I should "add ref"; I should not own the lock for _long_ here.
                m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
            }

            if (accessor == null)
            {
                m_Logger.LogInformation("HandleCallback_GetAttr_Handle: getting info for handle {Handle}: content not found", (uint) fileInfo.ContextTag);

                return IoResult.ENOENT;
            }

            try
            {
                return SetAttributesFromAccessor(ioRequestContext, accessor, ref stbuf, attributeFlags);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        protected IoResult SetAttributesFromAccessor(IIoRequestContext ioRequestContext, IVolumeObjectAccessor accessor, ref ApiFsoStatInfo stbuf, SetAttributeFlags attributeFlags)
        {
            m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: flags: {Flags}", accessor.Name, attributeFlags);

            if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_MODE) == SetAttributeFlags.FUSE_SET_ATTR_MODE)
            {
                SecurityAttributes securityAttributes = new()
                {
                    TraditionalPermissions = ((PosixPermissions) stbuf.StMode) | PosixPermissions.Valid,
                    UserID = SecurityAttributes.InvalidID,
                    GroupID = SecurityAttributes.InvalidID
                };

                m_Logger.LogTrace("SetAttributesFromAccessor: setting permissions to {Mode}", securityAttributes.TraditionalPermissions.ToString("x"));

                SystemErrorCode result = accessor.SetAttributes(ioRequestContext, FileAttributes.None, securityAttributes);

                if (result != SystemErrorCode.Success)
                {
                    m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: failed to set mode: {Result}", accessor.Path, result);

                    return SystemErrorCodeToOSErrorCode(result);
                }
            }

            if (((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_UID) == SetAttributeFlags.FUSE_SET_ATTR_UID) || ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_GID) == SetAttributeFlags.FUSE_SET_ATTR_GID))
            {
                SecurityAttributes securityAttributes = new()
                {
                    UserID = stbuf.OwningUserID,
                    GroupID = stbuf.OwningGroupID
                };

                SystemErrorCode result = accessor.SetAttributes(ioRequestContext, FileAttributes.None, securityAttributes);

                if (result != SystemErrorCode.Success)
                {
                    m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: failed to set owner: {Result}", accessor.Path, result);

                    return SystemErrorCodeToOSErrorCode(result);
                }
            }

            if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_SIZE) == SetAttributeFlags.FUSE_SET_ATTR_SIZE)
            {
                SystemErrorCode result = accessor.SetEndOfFile(stbuf.StSize, ioRequestContext);

                if (result != SystemErrorCode.Success)
                {
                    m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: failed to set size: {Result}", accessor.Path, result);

                    return SystemErrorCodeToOSErrorCode(result);
                }
            }

            if (((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_ATIME) == SetAttributeFlags.FUSE_SET_ATTR_ATIME) || (((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_MTIME) == SetAttributeFlags.FUSE_SET_ATTR_MTIME)))
            {
                m_Logger.LogTrace("SetAttributesFromAccessor: setting time per {Mode}", attributeFlags.ToString("x"));

                if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_ATIME_NOW) == SetAttributeFlags.FUSE_SET_ATTR_ATIME_NOW)
                {
                    stbuf.LastAccessTime.Mode = TimeUpdateMode.Current;
                }
                else if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_ATIME) == SetAttributeFlags.FUSE_SET_ATTR_ATIME)
                {
                    stbuf.LastAccessTime.Mode = TimeUpdateMode.UseTs;
                }
                else
                {
                    stbuf.LastAccessTime.Mode = TimeUpdateMode.Omit;
                }

                if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_MTIME_NOW) == SetAttributeFlags.FUSE_SET_ATTR_MTIME_NOW)
                {
                    stbuf.LastModificationTime.Mode = TimeUpdateMode.Current;
                }
                else if ((attributeFlags & SetAttributeFlags.FUSE_SET_ATTR_MTIME) == SetAttributeFlags.FUSE_SET_ATTR_MTIME)
                {
                    stbuf.LastModificationTime.Mode = TimeUpdateMode.UseTs;
                }
                else
                {
                    stbuf.LastModificationTime.Mode = TimeUpdateMode.Omit;
                }

                SystemErrorCode result = accessor.SetTimes(DateTime.MinValue, ApiTimeToSetTime(ref stbuf.LastAccessTime), ApiTimeToSetTime(ref stbuf.LastModificationTime), ioRequestContext);

                if (result != SystemErrorCode.Success)
                {
                    m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: failed to set times: {Result}", accessor.Path, result);

                    return SystemErrorCodeToOSErrorCode(result);
                }
            }

            VolumeObjectAllInformation attributeData = new();
            var getAttResult = accessor.GetAttributes(ref attributeData, ioRequestContext);

            if (getAttResult != SystemErrorCode.Success)
            {
                m_Logger.LogTrace("SetAttributesFromAccessor: {Path}: failed to get attributes: {Result}", accessor.Path, getAttResult);

                return SystemErrorCodeToOSErrorCode(getAttResult);
            }

            stbuf = GetStatInfo(attributeData);

            m_Logger.LogTrace("SetAttributesFromAccessor: {Path} (inode {Id})", accessor.Path, stbuf.INodeNumber);

            return SystemErrorCodeToOSErrorCode(SystemErrorCode.Success);
        }

        private IoResult HandleMkDir(nint request, ulong parentNodeID, string name, ApiFileAccessMode mode, ref ApiFsoStatInfo stat)
        {
            m_Logger.LogTrace("MkDir: {ParentNodeID}: {Name}", parentNodeID, name);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(parentNodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    CanonicObjectPathBuilder builder = new();

                    objectContext.GetPath(ioRequestContext, ref builder);
                    builder.Append(ioRequestContext, m_ObjectNameProvider.GetCanonicName(name));

                    CanonicObjectPath objectPath = builder.ToCanonicObjectPath()!;
                    VOAQueryResult result = new();

                    var accessor = m_Volume.GetVolumeObjectAccessor(objectPath, VoAccessFlags.GenericRead | VoAccessFlags.GenericWrite, VoShareModeX.Any, VoCreationDispositionX.CreateNew, VoAccessorOptions.OpenDirectory, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        VolumeObjectAllInformation attributeData = new();
                        var getAttResult = accessor.GetAttributes(ref attributeData, ioRequestContext);

                        if (getAttResult != SystemErrorCode.Success)
                        {
                            m_Logger.LogTrace("HandleMkDir: {Path}: failed to get attributes: {Result}", accessor.Path, getAttResult);
                        }

                        lock (m_LookupLock)
                        {
                            if (m_Lookup.TryGetValue(attributeData.Id, out LookupContext? entryContext))
                            {
                                entryContext.AddRef();
                            }
                            else
                            {
                                m_Lookup[attributeData.Id] = entryContext = new LookupContext(attributeData.Id, accessor.Object, objectContext);
                                // One ref to parent for this new child
                                objectContext.AddRef();
                                // One ref to self for this plus-lookup
                                entryContext.AddRef();
                            }
                        }

                        stat = GetStatInfo(attributeData);

                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleUnlink(nint request, ulong parentNodeID, string name)
        {
            m_Logger.LogTrace("Unlink: {ParentNodeID}: {Name}", parentNodeID, name);

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(parentNodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    CanonicObjectPathBuilder builder = new();

                    objectContext.GetPath(ioRequestContext, ref builder);
                    builder.Append(ioRequestContext, m_ObjectNameProvider.GetCanonicName(name));

                    CanonicObjectPath objectPath = builder.ToCanonicObjectPath()!;
                    VOAQueryResult result = new();

                    var accessor = m_Volume.GetVolumeObjectAccessor(objectPath, VoAccessFlags.Delete, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }

                    try
                    {
                        return SystemErrorCodeToOSErrorCode(accessor.SetDeleteFileInformation(true, ioRequestContext));
                    }
                    finally
                    {
                        accessor.Release(ioRequestContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleRename(nint request, ulong parentNodeID, string name, ulong newParentNodeID, string newName, ApiRenameFlags flags)
        {
            m_Logger.LogTrace("Rename: {ParentNodeID}+{Name} -> {NewParentNodeID}+{NewName}", parentNodeID, name, newParentNodeID, newName);

            bool replaceIfExists = ((flags & ApiRenameFlags.RENAME_NOREPLACE) == 0);

            if (((flags & ApiRenameFlags.RENAME_WHITEOUT) == ApiRenameFlags.RENAME_WHITEOUT) || ((flags & ApiRenameFlags.RENAME_EXCHANGE) == ApiRenameFlags.RENAME_EXCHANGE))
            {
                // Not supported
                return IoResult.EINVAL;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? sourceParentContext = TryGetLookupContext(parentNodeID);

                if (sourceParentContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    LookupContext? targetParentContext = TryGetLookupContext(newParentNodeID);

                    if (targetParentContext == null)
                    {
                        return IoResult.ENOENT;
                    }

                    try
                    {
                        CanonicObjectPathBuilder sourcePathBuilder = new(), targetPathBuilder = new();

                        sourceParentContext.GetPath(ioRequestContext, ref sourcePathBuilder);
                        sourcePathBuilder.Append(ioRequestContext, m_ObjectNameProvider.GetCanonicName(name));

                        targetParentContext.GetPath(ioRequestContext, ref targetPathBuilder);
                        targetPathBuilder.Append(ioRequestContext, m_ObjectNameProvider.GetCanonicName(newName));

                        CanonicObjectPath objectPath = sourcePathBuilder.ToCanonicObjectPath();
                        CanonicObjectPath newObjectPath = targetPathBuilder.ToCanonicObjectPath();

                        VOAQueryResult result = new();

                        // TODO: Consider directory here? Do I need to?
                        var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.Delete | VoAccessFlags.FileWriteAttributes, VoShareModeX.Any, VoCreationDispositionX.OpenExisting, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                        if (accessor == null)
                        {
                            m_Logger.LogTrace("Rename: failed to obtain source accessor: {Result}", result.SystemErrorCode);

                            return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                        }

                        try
                        {
                            SystemErrorCode moveResult = accessor.Move(newObjectPath, replaceIfExists, ioRequestContext);

                            m_Logger.LogTrace("Rename: move result: {Result}", moveResult);

                            return SystemErrorCodeToOSErrorCode(moveResult);
                        }
                        finally
                        {
                            accessor.Release(ioRequestContext);
                        }
                    }
                    finally
                    {
                        ReleaseLookupContext(ioRequestContext, targetParentContext);
                    }
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, sourceParentContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleWrite(nint request, ulong nodeID, IntPtr buf, nint size, nint off, ref ApiFsoInfo fileInfo, ref nint bytesWritten)
        {
            m_Stats.m_Count_Write++;

            m_Logger.LogTrace("Write: {NodeID}: {Off}+{Size}", nodeID, off, size);

            if (fileInfo.Valid == false)
            {
                return IoResult.EINVAL;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                IVolumeObjectAccessor? accessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
                }

                if (accessor == null)
                {
                    m_Logger.LogInformation("Write: getting info for handle {Handle}: content not found", (uint) fileInfo.ContextTag);

                    return IoResult.ENOENT;
                }

                var bufferAdapter = new BufferAdapter(buf, size);
                SystemErrorCode result = accessor.Write(false, false, (ulong) off, ref bufferAdapter, (uint) size, out uint bytesWrittenX, ioRequestContext);

                bytesWritten = (nint) bytesWrittenX;

                return SystemErrorCodeToOSErrorCode(result);
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        
        private IoResult HandleFlush(nint request, ref ApiFsoInfo fileInfo)
        {
            m_Logger.LogTrace("Flush: {AccessorID}", fileInfo.ContextTag);

            if (fileInfo.Valid == false)
            {
                return IoResult.EINVAL;
            }

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                IVolumeObjectAccessor? accessor;

                lock (m_AccessorLookup)
                {
                    // TODO: I should "add ref"; I should not own the lock for _long_ here.
                    m_AccessorLookup.TryGetValue((uint) fileInfo.ContextTag, out accessor);
                }

                if (accessor == null)
                {
                    m_Logger.LogInformation("Write: getting info for handle {Handle}: content not found", (uint) fileInfo.ContextTag);

                    return IoResult.ENOENT;
                }

                // TODO?

                return IoResult.SUCCESS;
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }

        private IoResult HandleStatFS(nint request, ref ApiFsStatInfo fsInfo)
        {
            return HandleCallback_GetFileSystemStats(ref fsInfo);
        }

        private IoResult HandleCreate(nint request, ulong parentNodeID, string name, ApiFileAccessMode mode, uint flags, ref ApiFsoCreateResponse response)
        {
             m_Logger.LogTrace("Create: {ParentNodeID}: {Name} {Mode} {Flags}", parentNodeID, name, mode, flags.ToString("x"));

            var ioRequestContext = AcquireIoRequestContext();

            try
            {
                LookupContext? objectContext = TryGetLookupContext(parentNodeID);

                if (objectContext == null)
                {
                    return IoResult.ENOENT;
                }

                try
                {
                    CanonicObjectPathBuilder builder = new();
                    CanonicObjectName on = m_ObjectNameProvider.GetCanonicName(name);

                    objectContext.GetPath(ioRequestContext, ref builder);
                    builder.Append(ioRequestContext, on);

                    CanonicObjectPath objectPath = builder.ToCanonicObjectPath()!;
                    VOAQueryResult result = new();

#warning TODO: Interpret the mode & flags!!

                    var accessor = m_Volume.GetVolumeObjectAccessor(objectPath!, VoAccessFlags.GenericRead | VoAccessFlags.GenericWrite, VoShareModeX.Any, VoCreationDispositionX.CreateNew, VoAccessorOptions.Standard, ref result, context: ioRequestContext);

                    if (accessor == null)
                    {
                        return SystemErrorCodeToOSErrorCode(result.SystemErrorCode);
                    }
                
                    IoResult res = HandleOpenViaAccessor(accessor, result, out uint handle);

                    response.Open.Handle = handle;

                    lock (m_LookupLock)
                    {
                        if (m_Lookup.TryGetValue(accessor.ObjectID, out LookupContext? entryContext))
                        {
                            entryContext.AddRef();
                        }
                        else
                        {
                            m_Lookup[accessor.ObjectID] = entryContext = new LookupContext(accessor.ObjectID, accessor.Object, objectContext);
                            // One ref to parent for this new child
                            objectContext.AddRef();
                            // One ref to self for this plus-lookup
                            entryContext.AddRef();
                        }
                    }

                    ApiFsoStatInfo stinfo = new();
                    var getAttResult = GetAttributesFromAccessor(ref stinfo, ioRequestContext, accessor);

                    if (getAttResult != IoResult.SUCCESS)
                    {
                        m_Logger.LogError("HandleCreate: {Path}: failed to get attributes: {Result}", accessor.Path, getAttResult);
                    }

                    response.Info = stinfo;

                    return res;
                }
                finally
                {
                    ReleaseLookupContext(ioRequestContext, objectContext);
                }
            }
            finally
            {
                ReleaseIoRequestContext(ioRequestContext);
            }
        }
        
        public IoResult HandleAccess(nint request, nint nodeID, ApiFileAccessMode mode)
        {
            m_Stats.m_Count_Access++;

            if (m_DefaultAccess)
            {
                return IoResult.ENOSYS;
            }

            return IoResult.SUCCESS;
        }

        public override void ReportStats()
        {
            // PInvoke.ReportStats(m_NativeHandle);

            OpStats current = m_Stats;
            StringBuilder sb = new();

            LogIfNonZero(sb, "Write", current.m_Count_Write - m_LastStats.m_Count_Write, current.m_Count_Write);
            LogIfNonZero(sb, "Access", current.m_Count_Access - m_LastStats.m_Count_Access, current.m_Count_Access);
            LogIfNonZero(sb, "Lookup", current.m_Count_Lookup - m_LastStats.m_Count_Lookup, current.m_Count_Lookup);
            LogIfNonZero(sb, "Forget", current.m_Count_Forget - m_LastStats.m_Count_Forget, current.m_Count_Forget);

            if (sb.Length > 0)
            {
                m_Logger.LogInformation("{Payload}", sb);
            }

            m_LastStats = current;
        }

        private static void LogIfNonZero(StringBuilder sb, string category, ulong count, ulong total)
        {
	        if (count > 0)
	        {
		        sb.AppendLine($"{category}: {count} ({total})");
	        }
        }
    }
}