uniform sampler2D texture;
uniform vec2 playerPos;
uniform vec2 screenSize;
uniform bool textured;

void main()
{
    vec2 screenPos = vec2(playerPos.x, screenSize.y - playerPos.y);
    // gl_Color garde le tint des sprites et la couleur des formes
    vec4 color = gl_Color;
    if (textured) color *= texture2D(texture, gl_TexCoord[0].xy);
    if (length(gl_FragCoord.xy - screenPos) < 90.0) color.a *= 0.4;
    gl_FragColor = color;
}
