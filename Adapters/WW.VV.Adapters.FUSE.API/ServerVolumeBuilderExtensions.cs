using Microsoft.Win32;

using WW.VV.Adapters.FUSE.Common;
using WW.VV.Api;

namespace WW.VV.Adapters.FUSE.API;

public static class ServerVolumeBuilderExtensions
{
    public static WW.VV.Api.IVolumeBuilder UseFuseAdapter(this WW.VV.Api.IVolumeBuilder builder)
    {
        WithFuseAdapterSupport(builder);

        if (builder.AdapterConfiguration != null)
        {
            if (builder.AdapterConfiguration is not WW.VV.Adapters.FUSE.Common.FuseAdapterConfiguration configuration)
            {
                throw new NotSupportedException($"Changing adapter type is not supported, {nameof(Adapters.Common.AdapterConfiguration)} defined already ({builder.AdapterConfiguration.GetType().FullName})");
            }
        }
        else
        {
            builder.AdapterConfiguration = new WW.VV.Adapters.FUSE.Common.FuseAdapterConfiguration();
        }

        return builder;
    }
    
    private static IVolumeBuilder WithFuseAdapterSupport(this IVolumeBuilder builder)
    {
        LocalRegistrar.RegisterTypes(builder.TypeRegistry);

        return builder;
    }
}