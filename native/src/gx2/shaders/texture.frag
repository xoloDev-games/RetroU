#version 330
uniform sampler2D uTexture;
uniform vec4 uEffects;
in vec2 vUV;
in vec4 vColor;
out vec4 fragColor;
void main() {
    vec4 center = texture(uTexture, vUV);
    vec4 color = center;
    if (uEffects.z > 0.5 || uEffects.w > 0.0) {
        vec2 d = 1.0 / vec2(textureSize(uTexture, 0));
        if (uEffects.z > 0.5) {
            vec3 nw = texture(uTexture, vUV + vec2(-1,-1)*d).rgb;
            vec3 ne = texture(uTexture, vUV + vec2(1,-1)*d).rgb;
            vec3 sw = texture(uTexture, vUV + vec2(-1,1)*d).rgb;
            vec3 se = texture(uTexture, vUV + vec2(1,1)*d).rgb;
            vec3 luma = vec3(0.299,0.587,0.114);
            float lm = dot(color.rgb,luma);
            float lnw = dot(nw,luma), lne = dot(ne,luma);
            float lsw = dot(sw,luma), lse = dot(se,luma);
            float low = min(lm,min(min(lnw,lne),min(lsw,lse)));
            float high = max(lm,max(max(lnw,lne),max(lsw,lse)));
            if (high-low > max(0.0234,high*0.10)) {
                vec2 dir = vec2(-((lnw+lne)-(lsw+lse)),(lnw+lsw)-(lne+lse));
                float reduce = max((lnw+lne+lsw+lse)*0.03125,0.0078125);
                dir = clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2(-8),vec2(8))*d;
                vec3 a = 0.5*(texture(uTexture,vUV-dir/6.0).rgb+texture(uTexture,vUV+dir/6.0).rgb);
                vec3 b = a*0.5+0.25*(texture(uTexture,vUV-dir*0.5).rgb+texture(uTexture,vUV+dir*0.5).rgb);
                float lb = dot(b,luma);
                color.rgb = (lb<low || lb>high) ? a : b;
            }
        }
        if (uEffects.w > 0.0) {
            vec3 n=texture(uTexture,vUV+vec2(0,d.y)).rgb;
            vec3 s=texture(uTexture,vUV-vec2(0,d.y)).rgb;
            vec3 e=texture(uTexture,vUV+vec2(d.x,0)).rgb;
            vec3 w=texture(uTexture,vUV-vec2(d.x,0)).rgb;
            vec3 lo=min(center.rgb,min(min(n,s),min(e,w)));
            vec3 hi=max(center.rgb,max(max(n,s),max(e,w)));
            color.rgb=clamp(color.rgb+(center.rgb-(n+s+e+w)*0.25)*uEffects.w,lo,hi);
        }
    }
    color *= vColor;
    if (uEffects.x > 0.5) {
        float scanline = 0.90 + 0.10 * cos(vUV.y * min(uEffects.y, 360.0) * 6.2831853);
        vec2 screen = vUV * 2.0 - 1.0;
        float vignette = 1.0 - 0.12 * dot(screen, screen);
        color.rgb *= scanline * vignette;
    }
    fragColor = color;
}
