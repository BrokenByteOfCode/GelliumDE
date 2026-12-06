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

void main()
{
	vec2 hp = pc.params.zw;
	vec4 sum = texture(texSampler, fragUv + vec2(-hp.x * 2.0, 0.0));
	sum += texture(texSampler, fragUv + vec2(-hp.x, hp.y)) * 2.0;
	sum += texture(texSampler, fragUv + vec2(0.0, hp.y * 2.0));
	sum += texture(texSampler, fragUv + vec2(hp.x, hp.y)) * 2.0;
	sum += texture(texSampler, fragUv + vec2(hp.x * 2.0, 0.0));
	sum += texture(texSampler, fragUv + vec2(hp.x, -hp.y)) * 2.0;
	sum += texture(texSampler, fragUv + vec2(0.0, -hp.y * 2.0));
	sum += texture(texSampler, fragUv + vec2(-hp.x, -hp.y)) * 2.0;
	outColor = vec4(sum.rgb * (1.0 / 12.0), 1.0);
}
