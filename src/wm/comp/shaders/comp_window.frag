#version 450

layout(set = 0, binding = 0) uniform sampler2D texSampler;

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
	vec2 halfSize = pc.dstRect.zw * 0.5;
	vec2 center = pc.dstRect.xy + halfSize;
	float radius = min(pc.viewport.z, min(halfSize.x, halfSize.y));
	float borderWidth = pc.params.y;
	float mask = 1.0;
	float d = 0.0;

	if (radius > 0.5 || borderWidth > 0.05)
	{
		d = sdRoundedBox(fragPos - center, halfSize, max(radius, 0.0));
		mask = 1.0 - smoothstep(-0.65, 0.65, d);
		if (mask <= 0.001)
		{
			discard;
		}
	}

	vec4 base;
	if (pc.params.x > 1.5)
	{
		float gradT = clamp((fragPos.y - pc.dstRect.y) / max(pc.dstRect.w, 1.0), 0.0, 1.0);
		vec3 topRgb = min(pc.uvRect.rgb + vec3(0.18), vec3(1.0));
		vec3 fillRgb = mix(topRgb, pc.uvRect.rgb, gradT);
		float fillAlpha = mix(pc.uvRect.a * 1.25, pc.uvRect.a * 0.72, gradT) * pc.viewport.w * mask;
		base = vec4(fillRgb * fillAlpha, fillAlpha);
	}
	else
	{
		vec4 tex = texture(texSampler, fragUv);
		float opacity = pc.viewport.w * mask;
		bool hasAlpha = pc.params.x > 0.5;
		base = hasAlpha ? (tex * opacity) : vec4(tex.rgb * opacity, opacity);
	}

	if (borderWidth > 0.05 && pc.borderColor.a > 0.001)
	{
		float inner = smoothstep(-borderWidth - 0.65, -borderWidth + 0.65, d);
		float borderAlpha = mask * inner * pc.borderColor.a * pc.viewport.w;
		vec4 borderPremul = vec4(pc.borderColor.rgb * borderAlpha, borderAlpha);
		outColor = borderPremul + base * (1.0 - borderAlpha);
	}
	else
	{
		outColor = base;
	}
}
