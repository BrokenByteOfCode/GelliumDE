#version 450

layout(push_constant) uniform CompPush
{
	vec4 dstRect;
	vec4 uvRect;
	vec4 viewport;
	vec4 params;
	vec4 borderColor;
} pc;

layout(location = 0) out vec2 fragPos;
layout(location = 1) out vec2 fragUv;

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
	vec2 pos = pc.dstRect.xy + pc.dstRect.zw * corner;
	vec2 ndc = (pos / pc.viewport.xy) * 2.0 - 1.0;

	gl_Position = vec4(ndc, 0.0, 1.0);
	fragPos = pos;
	fragUv = mix(pc.uvRect.xy, pc.uvRect.zw, corner);
}
