using WW.VV.Core.APIs;

namespace WW.VV.Adapters.FUSE.Common;

public static class LocalRegistrar
{
    public static void RegisterTypes(DynamicTypeRegistry registry)
    {
        registry.AddType(typeof(WW.VV.Adapters.Common.AdapterConfiguration), typeof(WW.VV.Adapters.FUSE.Common.FuseAdapterConfiguration));
    }
}
