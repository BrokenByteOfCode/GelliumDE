#version 450

layout(push_constant) uniform PushConstants
{
	vec2 viewport;
} pc;

layout(location = 0) in vec4 inRect;
layout(location = 1) in vec4 inClip;
layout(location = 2) in vec4 inColor0;
layout(location = 3) in vec4 inColor1;
layout(location = 4) in vec4 inUv;
layout(location = 5) in vec4 inStyle;

layout(location = 0) out vec2 fragPos;
layout(location = 1) out vec4 fragRect;
layout(location = 2) out vec4 fragClip;
layout(location = 3) out vec4 fragColor0;
layout(location = 4) out vec4 fragColor1;
layout(location = 5) out vec4 fragUv;
layout(location = 6) out vec4 fragStyle;
layout(location = 7) out vec2 fragTexCoord;

const vec2 kCorners[6] = vec2[6](
	vec2(0.0, 0.0),
	vec2(1.0, 0.0),
	vec2(1.0, 1.0),
	vec2(0.0, 0.0),
	vec2(1.0, 1.0),
	vec2(0.0, 1.0)
);

void main()
{
	vec2 corner = kCorners[gl_VertexIndex];
	float kind = inStyle.x;

	vec2 boxMin;
	vec2 boxMax;
	if (abs(kind - 2.0) < 0.25)
	{
		float pad = inStyle.z * 0.5 + 2.5;
		boxMin = min(inRect.xy, inRect.zw) - vec2(pad);
		boxMax = max(inRect.xy, inRect.zw) + vec2(pad);
	}
	else
	{
		float pad = (abs(kind - 0.0) < 0.25 || abs(kind - 1.0) < 0.25) ? (inStyle.z * 0.5 + 2.0) : 0.0;
		boxMin = inRect.xy - vec2(pad);
		boxMax = inRect.xy + inRect.zw + vec2(pad);
	}

	vec2 pos = mix(boxMin, boxMax, corner);
	vec2 screenPos = pos;
	if (abs(inStyle.w) > 0.0001 && abs(kind - 4.0) < 0.25)
	{
		vec2 center = inRect.xy + inRect.zw * 0.5;
		vec2 local = pos - center;
		float ca = cos(inStyle.w);
		float sa = sin(inStyle.w);
		screenPos = center + vec2(local.x * ca - local.y * sa, local.x * sa + local.y * ca);
	}
	vec2 ndc = (screenPos / pc.viewport) * 2.0 - 1.0;

	gl_Position = vec4(ndc, 0.0, 1.0);
	fragPos = pos;
	fragRect = inRect;
	fragClip = inClip;
	fragColor0 = inColor0;
	fragColor1 = inColor1;
	fragUv = inUv;
	fragStyle = inStyle;
	fragTexCoord = mix(inUv.xy, inUv.zw, corner);
}
