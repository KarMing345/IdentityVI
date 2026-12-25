#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"

class FIVOnlineRoomsImpl;

/**
 * 跨网络联机：用 Epic Online Services 登记房间号，并经由它的穿透 / 中转服务连接。
 * 玩家不需要账号，用这台电脑的设备 ID 匿名登录。
 * 密钥放在 Config/Windows/WindowsEngine.ini（不进 Git），没有填就当作没有这个功能。
 */
class FIVOnlineRooms : public TSharedFromThis<FIVOnlineRooms>
{
public:
	/** 联机房间号的长度；局域网房间号是 6 或 8 位，所以看长度就知道是哪一种。 */
	static constexpr int32 CodeLength = 5;

	FIVOnlineRooms();
	~FIVOnlineRooms();

	/** 有没有填好密钥。命令行 -IVOffline 可以强制关闭，给测试用。 */
	static bool IsConfigured();

	/** 完成时给出房间号；失败则为空。 */
	void OpenRoom(TFunction<void(const FString& Code)> Done);
	/** 完成时给出可以直接连接的地址；失败则为空，Error 为原因。 */
	void FindRoom(const FString& Code, TFunction<void(const FString& Address, const FString& Error)> Done);
	void CloseRoom();
	/** 登录过之后，引擎就会默认用 EOS 连线；局域网房间要另外指明。 */
	bool IsSignedIn() const;

	/** 去掉空格和横线、转大写、把容易看错的字换回来；不是联机房间号则为空。 */
	static FString NormalizeCode(const FString& Text);

private:
	TSharedPtr<FIVOnlineRoomsImpl> Impl;
};
