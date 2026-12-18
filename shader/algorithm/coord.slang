module coord;

/* # NOTE:
 *
 * NDC: (-1~1, -1~1), (0, 0) = center, (1, 1) = Top-right
 * Texcoord: (0~1, 0~1), (0, 0) = Top-left, (1, 1) = Bottom-right
 */

// Transform texcoord to NDC
public func texcoord_to_ndc(texcoord: float2)->float2
{
	return fma(texcoord, float2(2.0, -2.0), float2(-1, 1));
}

// Transform NDC to texcoord
public func ndc_to_texcoord(ndc: float2)->float2
{
	return fma(ndc, float2(0.5, -0.5), float2(0.5));
}

// Perspective division
public func w_div(v: float4)->float3
{
	return v.xyz / v.w;
}

// Barycentric interpolation
public func bary_mix<int L>(a: vector<float, L>, b: vector<float, L>, c: vector<float, L>, coord: float3)
	->vector<float, L>
{
	return a * coord.x + b * coord.y + c * coord.z;
}

// Get world position from given matrix
// - `inv_view_proj`: inverse view-projection matrix
// - `ndc`: NDC coordinate (-1 ~ 1)
// - `depth`: projected depth
[[ForceInline]]
public func get_world_pos(inv_view_proj: float4x4, ndc: float2, depth: float)->float3
{
	let x = ndc.x * inv_view_proj[0][0]
		+ ndc.y * inv_view_proj[0][1]
		+ depth * inv_view_proj[0][2]
		+ inv_view_proj[0][3];

	let y = ndc.x * inv_view_proj[1][0]
		+ ndc.y * inv_view_proj[1][1]
		+ depth * inv_view_proj[1][2]
		+ inv_view_proj[1][3];

	let z = ndc.x * inv_view_proj[2][0]
		+ ndc.y * inv_view_proj[2][1]
		+ depth * inv_view_proj[2][2]
		+ inv_view_proj[2][3];

	let w = ndc.x * inv_view_proj[3][0]
		+ ndc.y * inv_view_proj[3][1]
		+ depth * inv_view_proj[3][2]
		+ inv_view_proj[3][3];

	return float3(x, y, z) / w;
}

// Get view-space position from inverse projection matrix
// - `inv_proj`: inverse projection matrix
// - `ndc`: NDC coordinate (-1 ~ 1)
// - `depth`: projected depth
[[ForceInline]]
public func get_view_pos(inv_proj: float4x4, ndc: float2, depth: float)->float3
{
	let x = ndc.x * inv_proj[0][0];
	let y = ndc.y * inv_proj[1][1];
	let z = depth * inv_proj[2][2] + inv_proj[2][3];
	let w = depth * inv_proj[3][2] + inv_proj[3][3];
	return float3(x, y, z) / w;
}

// Get projected depth gradient d(depth)/d(pixel)
// - `inv_proj`: inverse projection matrix
// - `ndc`: NDC coordinate
// - `depth`: Reverse-Z depth
// - `world_normal`: World space normal
// - `extent`: Extent, can be non-integer for different scaling
//
// NOTE: z-depth is a linear transformation of ndc coordinate on the same plane
[[ForceInline]]
public func get_projected_depth_gradient(
	inv_proj: float4x4,
	view: float4x4,
	ndc: float2,
	depth: float,
	world_normal: float3,
	extent: float2
)
	->float2
{
	static const let SMALL_EPS = 1e-6;

	let view_normal = mul(view, float4(world_normal, 0.0)).xyz;
	let view_pos = get_view_pos(inv_proj, ndc, depth);
	let near = 1.0 / inv_proj[3][2];  // Assumes reverse-z
	let c = dot(view_normal, view_pos);
	let c_safe = select(abs(c) < SMALL_EPS, -SMALL_EPS, c);
	let focus = 1.0 / float2(inv_proj[0][0], inv_proj[1][1]);
	let d_depth = near * view_normal.xy / (focus * c_safe) * (float2(2, -2) / extent);

	return d_depth;
}


