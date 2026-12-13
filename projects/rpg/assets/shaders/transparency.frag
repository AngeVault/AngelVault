uniform sampler2D texture;
uniform vec2 playerPos;
uniform vec2 screenSize;


void main()
{
	vec2 screenPos = vec2(playerPos.x, screenSize.y-playerPos.y);
	vec2 dir = gl_FragCoord-screenPos;
	float size = length(dir);
	if(size < 90.0)gl_FragColor = vec4(texture2D(texture, gl_TexCoord[0]).rgb, texture2D(texture, gl_TexCoord[0]).a*0.4);
	else gl_FragColor = texture2D(texture, gl_TexCoord[0].xy);
}