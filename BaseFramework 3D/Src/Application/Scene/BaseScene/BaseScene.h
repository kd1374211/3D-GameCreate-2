#pragma once
#include "../../FadeManager/FadeManager.h"

class BaseScene
{
public:

	BaseScene() = default;
	virtual ~BaseScene() = default;

	// --- 初期化 ---
	virtual void Init();

	// --- 更新 ---
	void PreUpdate();
	void Update();
	void PostUpdate();
	void PreJoltUpdate();
	void JoltUpdate();
	void PostJoltUpdate();

	// --- 描画 ---
	void PreDraw();
	void Draw();
	void DrawSprite();
	void DrawDebug();

	// --- オブジェクトリスト ---
	// オブジェクトリストを取得
	const std::list<std::shared_ptr<KdGameObject>>& GetObjList() { return m_objList; }

	// オブジェクトリストに追加
	void AddObject(const std::shared_ptr<KdGameObject>& obj) { m_objList.push_back(obj); }

protected:

	// --- シーンごとのイベント（継承先で必要ならオーバーライドする） ---
	virtual void Event();
	virtual void PostJoltEvent() {}

	// --- 共通の準備処理 ---
	void CreateStageViewCamera(float viewDistance);		// ステージを回りながら見るカメラを作る（背景のステージを生成した後に呼ぶ）
	void UseMenuCursor();								// カーソルを表示して、固定を解除する
	void UsePlayCursor();								// カーソルを非表示にして、固定する

	// 全オブジェクトのアドレスをリストで管理
	std::list<std::shared_ptr<KdGameObject>> m_objList;

private:

	// 全オブジェクトの同じ関数を呼ぶ（ポリモーフィズム）
	template <typename Func, typename... Args>
	void ForEachObject(Func func, Args&&... args)
	{
		for (auto& obj : m_objList)
		{
			((*obj).*func)(args...);
		}
	}
};