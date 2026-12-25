#pragma once

#include "CoreMinimal.h"

/**
 * 房间号：把房主的网络位置变成 6 个字符，朋友输入就能直接连上，不用搜索，也不用服务器。
 * 字符不含 I L O U，避免看错；输入时大小写、空格、横线都可以。
 */
namespace IVRoomCode
{
	constexpr int32 BasePort = 7777;
	/** 端口被占用时引擎会往后换，房间号最多记得住后面 3 个。 */
	constexpr int32 PortCount = 4;

	/** Address 例如 192.168.1.23。常见的局域网与 VPN 网段得到 6 位；其他网段 8 位；无法表示则为空。 */
	IDENTITYVI_API FString Encode(const FString& Address, int32 Port);
	/** 得到 IP:端口；号码不对则为空。 */
	IDENTITYVI_API FString Decode(const FString& Code);
	/** 给人看的样子：7K39QF → 7K3-9QF。 */
	IDENTITYVI_API FString Format(const FString& Code);
	/** 虚拟局域网（Radmin、Hamachi、Tailscale）的地址。 */
	IDENTITYVI_API bool IsVpn(const FString& Address);
}
