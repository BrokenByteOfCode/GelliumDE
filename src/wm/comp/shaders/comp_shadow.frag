#version 450

layout(push_constant) uniform CompPush
{
	vec4 dstRect;
	vec4 uvRect;
	vec4 viewport;
	vec4 params;
	vec4 borderColor;
} pc;

layout(location = 0) in vec2 fragPos;
layout(location = 1) in vec2 fragUv;

layout(location = 0) out vec4 outColor;

float sdRoundedBox(vec2 p, vec2 halfSize, float radius)
{
	vec2 q = abs(p) - halfSize + vec2(radius);
	return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - radius;
}

void main()
{
	vec2 halfSize = pc.uvRect.zw * 0.5;
	vec2 center = pc.uvRect.xy + halfSize;
	float radius = min(pc.viewport.z, min(halfSize.x, halfSize.y));
	float blurRadius = max(pc.params.x, 1.0);
	float shadowOpacity = pc.params.y * pc.viewport.w;

	float d = sdRoundedBox(fragPos - center, halfSize, radius);
	float sigma = blurRadius * 0.48;
	float t = clamp((d + sigma * 0.35) / (blurRadius * 1.15), 0.0, 1.0);
	float falloff = (1.0 - t);
	falloff = falloff * falloff * (3.0 - 2.0 * falloff);
	float alpha = shadowOpacity * falloff;

	if (alpha <= 0.001)
	{
		discard;
	}

	outColor = vec4(0.0, 0.0, 0.0, alpha);
}
