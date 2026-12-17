#pragma once
// Local-only bridge URL: no Spotify credentials are stored on Aura.
static String bridgeURL,bridgeKey;
static bool bridgeAddress(String u){if(!u.startsWith("http://"))return false;String a=u.substring(7);int col=a.indexOf(':');if(col<0||a.indexOf('/')>=0)return false;String host=a.substring(0,col),port=a.substring(col+1);IPAddress addr;if(!addr.fromString(host)||!port.length())return false;for(unsigned i=0;i<port.length();i++)if(!isDigit(port[i]))return false;int p=port.toInt();return p>0&&p<=65535&&(addr[0]==10||(addr[0]==192&&addr[1]==168)||(addr[0]==172&&addr[1]>=16&&addr[1]<=31));}
static std::atomic<int> bridgeCommand(0);static std::atomic<bool> bridgePlaying(false);
