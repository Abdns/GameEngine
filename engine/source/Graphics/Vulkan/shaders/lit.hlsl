#include "interop/Surface.h"

struct vs_output
{
	float4 Position : SV_Position;
	[[vk::location(0)]] float3 Color         : COLOR0;
	[[vk::location(1)]] float2 UV            : TEXCOORD0;
	[[vk::location(2)]] float3 WorldPosition : TEXCOORD1;
	[[vk::location(3)]] float3 WorldNormal   : TEXCOORD2;
	[[vk::location(4)]] float3 SeamLight     : TEXCOORD3;
};

float D_GGX(float3 N, float3 H, float roughness)
{
	float a = max(roughness * roughness, 0.001);
	float a2 = a * a;

	float NoH = saturate(dot(N, H));
	float d = NoH * NoH * (a2 - 1.0) + 1.0;

	return a2 / (PI * d * d);
}

float G_SmithGGX(float3 N, float3 V, float3 L, float roughness)
{
	float NoV = saturate(dot(N, V));
	float NoL = saturate(dot(N, L));

	float a = max(roughness * roughness, 0.001);
	float a2 = a * a;

	float termV = NoL * sqrt(a2 + (1.0 - a2) * NoV * NoV);
	float termL = NoV * sqrt(a2 + (1.0 - a2) * NoL * NoL);

	return (2.0 * NoV * NoL) / max(termV + termL, 1e-7);
}

float3 F_Schlick(float VoH, float3 F0)
{
	float f = pow(1.0 - saturate(VoH), 5.0);
	return F0 + (1.0 - F0) * f;
}

float3 DiffuseBRDF(float3 diffuseColor)
{
	return diffuseColor / PI;
}

float3 SpecularBRDF(float D, float G, float3 F, float NoV, float NoL)
{
	return (D * G * F) / max(4.0 * NoV * NoL, 1e-7);
}

float3 BRDF(float3 N, float3 V, float3 L, float3 baseColor, float roughness, float metallic)
{
	float NoV = saturate(dot(N, V));
	float NoL = saturate(dot(N, L));

	if (NoV <= 0.0 || NoL <= 0.0) return float3(0.0, 0.0, 0.0);

	float3 H = SafeNormalize(V + L);

	roughness = clamp(roughness, 0.04, 1.0);
	metallic = saturate(metallic);

	float3 F0 = lerp(float3(0.04, 0.04, 0.04), baseColor, metallic);
	float D = D_GGX(N, H, roughness);
	float G = G_SmithGGX(N, V, L, roughness);
	float3 F = F_Schlick(dot(V, H), F0);
	float3 kD = (1.0 - F) * (1.0 - metallic);

	float3 diffuse = DiffuseBRDF(baseColor) * kD;
	float3 specular = SpecularBRDF(D, G, F, NoV, NoL);

	return diffuse + specular;
}

bool IsStoredAt(float2 texel, uint object, float3 position)
{
	surface_point stored = LoadPoint((int2)texel);
	return stored.Object == object && distance(stored.Position, position) < 2.5 * Scene.Projections[object].TexelSize;
}

float4 SurfaceLight(uint object, float3 position, float2 uv, float3 N, float3 L)
{
	if (object == SURFACE_NONE) return float4(Globals.SkyColor, 1.0);

	float3 place  = ToTexels(object, float4(position, 1.0));
	float3 facing = CardNormal(object, N);
	float2 texel  = UnwrapTexel(object, uv);
	bool   found  = Scene.Projections[object].UnwrapTexels > 0.0;
	for (uint side = 0; side < 3 && !found; ++side)
	{
		uint   axis  = (LongestAxis(facing) + side) % 3;
		float2 other = CardTexel(object, axis, facing[axis] < 0.0, place);
		found = IsStoredAt(other, object, position);
		if (found || side == 0) texel = other;
	}

	float4 light = Tex[TEXTURE_SLOT_SURFACE_LIGHT].SampleLevel(Samp, texel / SURFACE_ATLAS_SIZE, 0.0);
	if (dot(N, L) > 0.0 && (!found || (light.a > 0.001 && light.a < 0.999)))
	{
		surface_point pixel = { position, N, object };
		light.a = TraceRay(pixel, SurfaceRay(0, SURFACE_SUN_RAY, pixel), true) == HIT_NOTHING ? 1.0 : 0.0;
	}
	return light;
}

float3 HeatColor(float3 light)
{
	const float3 luma = float3(0.2126, 0.7152, 0.0722);
	float stops = log2((dot(light, luma) + 0.001) / (dot(Globals.SkyColor, luma) + 0.001));
	float heat  = clamp(stops / 3.0, -0.5, 0.5);
	return pow(float3(0.5 + heat, 0.5, 0.5 - heat), 2.2);
}

float3 VertexLight(draw_params params, uint vertexID)
{
	float2 texel = UnwrapTexel(params.Surface - 1, LoadVertex(params.Vertices, vertexID).UV);
	return Tex[TEXTURE_SLOT_SURFACE_LIGHT].SampleLevel(Samp, texel / SURFACE_ATLAS_SIZE, 0.0).rgb;
}

float3 SeamLight(draw_params params, uint vertexID, float3 position)
{
	uint object = params.Surface - 1;
	if (object == SURFACE_NONE || Scene.Projections[object].UnwrapTexels == 0.0) return 0.0;

	uint   seam  = LoadIndex(params.Indices, params.IndexCount + vertexID);
	uint   copy  = seam;
	float4 light = 0.0;
	do
	{
		light += float4(VertexLight(params, copy), 1.0);
		copy   = LoadIndex(params.Indices, params.IndexCount + params.VertexCount + copy);
	}
	while (copy != seam && light.a < 64.0);

	float3 place = mul(params.Model, float4(LoadVertex(params.Vertices, seam).Position, 1.0)).xyz;
	float  fade  = saturate(1.0 - distance(place, position) / (SURFACE_SEAM_FADE * Scene.Projections[object].TexelSize));
	return (light.rgb / light.a - VertexLight(params, seam)) * fade * fade;
}

vs_output VSMain(uint vertexID : SV_VertexID)
{
	draw_params params = LoadDrawParams(draw_params);
	vertex v = LoadVertex(params.Vertices, vertexID);

	vs_output output;
	float4 WorldPosition = mul(params.Model, float4(v.Position, 1.0));

	output.Position = mul(Globals.ViewProj, WorldPosition);
	output.Color = v.Color;
	output.UV = v.UV;
	output.WorldPosition = WorldPosition.xyz;
	output.WorldNormal = TransformNormal((float3x3)params.Model, v.Normal);
	output.SeamLight = SeamLight(params, vertexID, output.WorldPosition);

	return output;
}

float4 PSMain(vs_output input) : SV_Target
{
	draw_params params = LoadDrawParams(draw_params);

	float3 N = SafeNormalize(input.WorldNormal);
	float3 V = SafeNormalize(Globals.CameraPosition - input.WorldPosition);
	float3 L = SafeNormalize(Globals.LightDir);

	float3 baseColor = input.Color * params.Material.Color.rgb;
	float roughness = 0.5;
	float metallic = 0.0;

	float4 surfaceLight = SurfaceLight(params.Surface - 1, input.WorldPosition, input.UV, N, L);
	surfaceLight.rgb = max(surfaceLight.rgb + input.SeamLight, 0.0);
	float NoL = saturate(dot(N, L));
	float3 direct = BRDF(N, V, L, baseColor, roughness, metallic) * Globals.LightColor * NoL * surfaceLight.a;
	float3 indirect = baseColor * (1.0 - metallic) * surfaceLight.rgb;
	float3 color = direct + indirect + baseColor * params.Material.Emission;
	if (Globals.HeatView) color = HeatColor(surfaceLight.rgb) * pow(lerp(0.55, 1.0, saturate(dot(N, V))), 2.2);

	return float4(color, 1.0);
}
