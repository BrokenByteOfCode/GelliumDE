#version 450

layout(set = 0, binding = 0) uniform sampler2D uAtlas;
layout(set = 0, binding = 1) uniform sampler2D uImage;

layout(location = 0) in vec2 fragPos;
layout(location = 1) in vec4 fragRect;
layout(location = 2) in vec4 fragClip;
layout(location = 3) in vec4 fragColor0;
layout(location = 4) in vec4 fragColor1;
layout(location = 5) in vec4 fragUv;
layout(location = 6) in vec4 fragStyle;
layout(location = 7) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;

float sdRoundedBox(vec2 p, vec2 b, float r)
{
	vec2 q = abs(p) - b + vec2(r);
	return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

float sdSegment(vec2 p, vec2 a, vec2 b)
{
	vec2 pa = p - a;
	vec2 ba = b - a;
	float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
	return length(pa - ba * h);
}

vec4 premulOver(vec4 src, vec4 dst)
{
	return src + dst * (1.0 - src.a);
}

void main()
{
	if (fragPos.x < fragClip.x || fragPos.y < fragClip.y ||
		fragPos.x > fragClip.x + fragClip.z || fragPos.y > fragClip.y + fragClip.w)
	{
		discard;
	}

	float kind = fragStyle.x;
	float radius = fragStyle.y;
	float strokeW = fragStyle.z;

	if (abs(kind - 3.0) < 0.25)
	{
		float cov = texture(uAtlas, fragTexCoord).r;
		float a = fragColor0.a * cov;
		if (a <= 0.001)
		{
			discard;
		}
		outColor = vec4(fragColor0.rgb * a, a);
		return;
	}

	if (abs(kind - 4.0) < 0.25)
	{
		vec2 halfSz = fragRect.zw * 0.5;
		vec2 center = fragRect.xy + halfSz;
		float mask = 1.0;
		if (radius > 0.0)
		{
			float r = min(radius, min(halfSz.x, halfSz.y));
			float d = sdRoundedBox(fragPos - center, halfSz, r);
			mask = clamp(0.5 - d, 0.0, 1.0);
		}
		if (mask <= 0.001)
		{
			discard;
		}
		vec4 tex = texture(uImage, fragTexCoord);
		outColor = tex * (fragColor0.a * mask);
		return;
	}

	if (abs(kind - 2.0) < 0.25)
	{
		float d = sdSegment(fragPos, fragRect.xy, fragRect.zw) - strokeW * 0.5;
		float cov = clamp(0.5 - d, 0.0, 1.0);
		float a = fragColor0.a * cov;
		if (a <= 0.001)
		{
			discard;
		}
		outColor = vec4(fragColor0.rgb * a, a);
		return;
	}

	if (abs(kind - 1.0) < 0.25)
	{
		vec2 halfSz = fragRect.zw * 0.5;
		vec2 center = fragRect.xy + halfSz;
		vec2 rel = fragPos - center;
		float dist = length(rel);
		float r = radius;

		if (strokeW <= 0.0)
		{
			float cov = clamp(0.5 - (dist - r), 0.0, 1.0);
			float a = fragColor0.a * cov;
			if (a <= 0.001)
			{
				discard;
			}
			outColor = vec4(fragColor0.rgb * a, a);
			return;
		}

		float ringD = abs(dist - r) - strokeW * 0.5;
		float span = fragUv.y - fragUv.x;
		if (span > 0.001 && span < 6.28)
		{
			float ang = atan(rel.y, rel.x);
			float a0 = fragUv.x;
			float relAng = mod(ang - a0, 6.2831853);
			if (relAng > span)
			{
				vec2 p0 = vec2(cos(a0), sin(a0)) * r;
				vec2 p1 = vec2(cos(fragUv.y), sin(fragUv.y)) * r;
				float capD = min(length(rel - p0), length(rel - p1)) - strokeW * 0.5;
				ringD = capD;
			}
		}

		float cov = clamp(0.5 - ringD, 0.0, 1.0);
		float a = fragColor0.a * cov;
		if (a <= 0.001)
		{
			discard;
		}
		outColor = vec4(fragColor0.rgb * a, a);
		return;
	}

	vec2 halfSz = fragRect.zw * 0.5;
	vec2 center = fragRect.xy + halfSz;
	float r = min(radius, min(halfSz.x, halfSz.y));
	float d = sdRoundedBox(fragPos - center, halfSz, r);

	vec4 fillBase = fragColor0;
	if (fragUv.w > 0.5)
	{
		vec2 uvLocal = clamp((fragPos - fragRect.xy) / max(fragRect.zw, vec2(1.0)), 0.0, 1.0);
		float t = fragUv.w > 1.5 ? clamp((uvLocal.x + uvLocal.y) * 0.5, 0.0, 1.0) : uvLocal.y;
		fillBase = mix(fragColor0, fragColor1, t);
	}

	vec4 acc = vec4(0.0);
	if (fillBase.a > 0.001)
	{
		float fillCov = clamp(0.5 - d, 0.0, 1.0);
		float fa = fillBase.a * fillCov;
		acc = vec4(fillBase.rgb * fa, fa);
	}

	if (strokeW > 0.001 && fragColor1.a > 0.001 && fragUv.w < 0.5)
	{
		float borderDist = abs(d + strokeW * 0.5) - strokeW * 0.5;
		float borderCov = clamp(0.5 - borderDist, 0.0, 1.0);
		if (fragUv.z > 0.5)
		{
			float perim = abs(fragPos.x - fragRect.x) + abs(fragPos.y - fragRect.y);
			float phase = mod(perim, fragUv.z * 2.0);
			if (phase > fragUv.z)
			{
				borderCov = 0.0;
			}
		}
		float ba = fragColor1.a * borderCov;
		vec4 strokePremul = vec4(fragColor1.rgb * ba, ba);
		acc = premulOver(strokePremul, acc);
	}

	if (acc.a <= 0.001)
	{
		discard;
	}

	outColor = acc;
}
