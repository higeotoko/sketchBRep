#include "Messages.h"
#include "CrashLog.h"
#include "InputLinks.h"
#include "ListNames.h"

#include <QObject>
#include <QRegularExpression>

namespace sbr::app {
namespace {

struct Entry {
  const char* core;   // substring of the core message
  const char* user;   // explanation, ideally with the next step
};

// Ordered: more specific phrases first.
const Entry kEntries[] = {
    {"give 'height' (the walls' height, mm): there is no level above this storey to stop at",
     "この階の上にレベルが無いので、壁の高さが決まりません。「壁の高さ」に mm で入れるか、レベル（軒高など）を足します"},
    // Lane uifuzz1
    {"Nothing to trim or extend: the object is not there", "相手の線がもうありません。線を選び直します"},
    {"The selected edges are not connected: the path breaks off at", "選んだ線が途中で切れています。つながった 1 本の道筋になるように選び直します"},
    {"Shell failed: no room left inside for a hollow", "この厚みでは中が残りません。厚みを小さくします"},
    {"Shell failed", "この厚みでは中空にできません。厚みを小さくするか、開ける面を選び直します"},
    {"Fillet failed", "この半径では丸められません。半径を小さくするか、辺を選び直します"},
    {"Chamfer failed", "この幅では面取りできません。幅を小さくするか、辺を選び直します"},
    {"brace must be on one grid line", "筋かいは、1 本の通り芯の上に置きます。通り芯に合わない筋かいがあります"},
    // Lane blankwalk2 (S8)
    {"A wall already stands on this line",
     "この線の上には、もう壁があります。種類や厚さを変える時は、選択ツールでその壁を選び、右の「属性」で変えます。描き直す時は、その壁を Delete で消してから描きます"},
    {"A wall segment is shorter than the wall is thick", "壁の厚さより短い所があります。点の間を、壁の厚さより長くします"},
    {"There are no walls", "壁がまだありません。壁を描いてから押します"},
    {"Cannot open BRep file", "BREPファイルを開けません。保存先やファイルを確認します"},
    {"Not a SketchBRep file", "SketchBRep のファイルではありません"},
    {"Corrupt project file: ", "ファイルが壊れています。"},
    {"Empty or unreadable BRep file", "BREPファイルが空か、OCCTテキストBREPとして読み込めません"},
    {"Invalid BRep geometry", "BREPの形状が不正です。元のソフトで形状を確認します"},
    {"Cannot read IGES file", "IGESファイルを読み込めません。ファイル形式や保存先を確認します"},
    {"No supported geometry in IGES file", "読み込める幾何形状がIGESファイルにありません"},
    {"IGES transfer was incomplete", "IGESの一部の形状を変換できませんでした。今回は取り込んでいません"},
    {"Invalid IGES geometry", "IGESの変換結果が不正なため取り込んでいません"},
    {"Could not write BRep file", "BREPファイルを作成できません。保存先を確認します"},
    {"Could not write IGES file", "IGESファイルを作成できません。保存先を確認します"},
    {"Could not finish writing BRep file", "BREPを書き込み終えられませんでした。空き容量や保存先を確認します"},
    {"Could not finish writing IGES file", "IGESを書き込み終えられませんでした。空き容量や保存先を確認します"},
    {"IGES geometry transfer failed", "この形状をIGESに変換できませんでした。元の形状を確認します"},
    {"STL export requires faces or solids", "STLに書き出せる面や立体がありません。線図だけの場合は、先に面を生成します"},
    {"STL tolerance must be", "STLの近似精度は0.001 mm以上、角度は0.01〜3ラジアンで指定します"},
    {"STL float precision collapses", "原点から遠すぎるか、非常に細かい形状がSTLの数値精度でつぶれます。原点に近づけるかSTEP形式で書き出します"},
    {"STL coordinates exceed", "STLの数値で表せない座標です。原点に近づけるかSTEP形式で書き出します"},
    {"Cannot export invalid geometry to STL", "形状が不正なためSTLに書き出せません。形状を確認します"},
    {"STL tessellation failed", "STL用の三角形メッシュを作れませんでした。形状や近似精度を確認します"},
    {"Could not write STL file", "STLファイルを作成できません。保存先や書き込み権限を確認します"},
    {"Could not finish writing STL file", "STLを書き込み終えられませんでした。空き容量や保存先を確認します"},
    {"Select curve edges for a face", "面の輪郭にする線・円弧を選択します"},
    {"Face boundary is hidden or locked", "輪郭の線図が非表示またはロックされています。表示・ロック解除して選び直します"},
    {"Face boundary is outside the editing context", "同じグループ内の輪郭を選択します。グループの中の線は、編集に入ってから選びます"},
    {"Face boundary changed; select the edges again", "輪郭の線が編集で変わりました。辺を選び直します"},
    {"Select at most 4096 boundary edges", "選択する辺が多すぎます。レイヤ全体ではなく、面にしたい輪郭の辺だけを選択します（4096本まで）"},
    {"Face boundary branches or contains duplicate edges", "輪郭が枝分かれしているか、線が重複しています。1つの輪郭に必要な線だけを選びます"},
    {"The curves do not form a single loop", "複数の輪郭や余分な線が含まれています。面にしたい1つの輪郭だけを選択します"},
    {"The loop is not closed", "輪郭が閉じていません。線の不足・端点の隙間・つなぎ忘れを確認します"},
    {"Cancelled by the user", "計算を中止しました"},
    {"Openings go through the side of a wall", "開口は壁の側面にあけるものです。ここは床やブロックの縁なので、あけると奥まで全部くり抜いてしまいます。床の開口は上の面に矩形を描いてプッシュ/プルで抜きます"},
    {"The opening would cut the wall in two", "この開口だと壁が 2 つに分かれてしまうので中止しました。高さか腰の高さを見直します"},
    {"A face would no longer be flat", "面が平らでなくなるので動かせません。辺ごと・面ごと動かすか、先に線を引いて面を分けます"},
    {"A face would fold over", "面が裏返ってしまうので動かせません。動かす量を小さくします"},
    {"A face would collapse", "面がつぶれてしまうので動かせません"},
    {"Two corners would meet", "角どうしが重なって辺が消えてしまうので動かせません"},
    {"The solid would cross itself", "形が自分自身と交差してしまうので動かせません"},
    {"The solid would come apart", "ソリッドが閉じなくなるので動かせません"},
    {"The solid would have no volume", "体積がなくなってしまうので動かせません"},
    {"The moved shape would not be a valid solid", "動かすと正しいソリッドにならないので中止しました"},
    {"Only shapes with flat faces can be reshaped by moving corners", "曲面のある形は角や辺を動かして変形できません（平らな面と直線の辺だけの形で使えます）"},
    {"Only shapes with straight edges can be reshaped by moving corners", "曲線の辺がある形は角や辺を動かして変形できません"},
    {"The point to move is not a corner of the shape", "動かそうとした点が形の角ではありません（前の編集で形が変わった可能性があります）"},
    {"Only solids, faces and open shapes can be reshaped by moving corners", "角や辺を動かせるのはソリッド・面・開いた形だけです"},
    {"Component instances cannot be reshaped directly", "コンポーネントは直接変形できません。ダブルクリックで中を編集します"},
    {"A mirrored component cannot be exploded", "鏡像の配置は分解できません。先に同じ向きでもう一度「鏡像」にして元に戻してから分解します"},
    {"This placement is stretched on its own; edit the shared component", "この配置だけ伸縮しているので、ここからは共有の定義を編集できません。ほかの配置から編集する（この配置にも反映）か、右クリック >「この配置だけ独立」で伸縮を焼き込んだ専用の定義にしてから編集します"},
    {"A placement both mirrored and stretched cannot be baked yet", "鏡像で、しかも伸縮した配置は、まだ焼き込めません。先に鏡像を元に戻します"},
    {"A stretched placement with a component inside cannot be baked yet", "中にコンポーネントを含む配置の伸縮は、まだ焼き込めません"},
    {"This is already the only placement of the component", "この配置しかないコンポーネントなので、独立させる必要はありません"},
    {"The component has no parameter", "このコンポーネントにはその寸法がありません"},
    {"The red axis must not point along the blue axis", "赤軸は青軸と同じ向きにはできません。横方向の点をクリックします"},
    {"Axis must be 0 (red), 1 (green) or 2 (blue)", "軸は 赤(0)・緑(1)・青(2) のどれかで指定します"},
    {"The component could not be mirrored", "このコンポーネントは鏡像にできませんでした"},
    {"Operation would split the solid", "この操作ではソリッドが分断されてしまいます。距離を小さくするか、貫通させたい場合は開口として面に描いた形を押し込みます"},
    {"Push/pull requires a valid solid", "ソリッドが閉じていないためプッシュ/プルできません"},
    {"Only planar faces of profiles can be pushed/pulled", "曲面のプッシュ/プルはソリッドの面だけでできます"},
    {"Too many face regions for one curved stroke", "この曲線は分割する面が多すぎるため、処理を取り消しました。範囲を分けて描きます"},
    {"Split curve missing", "面を分割する曲線のデータがありません"},
    {"Split produced invalid geometry", "面を分割すると不正な形状になるため、処理を取り消しました"},
    {"Only planar faces can be pushed/pulled", "この面はプッシュ/プルできません"},
    {"Distance must be non-zero", "距離が 0 です。マウスで方向を示すか、0 以外の値を入力します"},
    {"Push/pull distance must be non-zero", "距離が 0 です"},
    {"Extrusion distance must be non-zero", "押出距離が 0 です"},
    {"Component instances cannot be pushed/pulled", "コンポーネントは直接プッシュ/プルできません。定義の寸法をパネルで変えるか、分解してから編集します"},
    {"Referenced face is ambiguous", "編集の基準にしていた面が、前の編集で 2 つ以上に分かれ、どれのことか決められません（違う面を編集しないよう中止しました）。面を選び直します"},
    {"Referenced curved face is ambiguous", "編集の基準にしていた曲面がどれか決められません（違う面を編集しないよう中止しました）。面を選び直します"},
    {"Referenced face no longer exists (topology changed by an earlier edit)", "編集の基準にしていた面が、前の編集で形が変わったため見つかりません（取り違えて別の面を編集しないよう中止しました）。面を選び直します"},
    {"Referenced face no longer exists", "編集の基準にしていた面が見つからなくなりました（取り違えて別の面を編集しないよう中止しました）。面を選び直します"},
    {"Referenced curved face no longer exists", "編集の基準にしていた曲面が見つからなくなりました。面を選び直します"},
    {"The loop is not planar", "輪郭が同じ平面上にありません（曲面はロフトなどで作れます）"},
    {"The loop crosses itself", "輪郭が自分自身と交差しています"},
    {"Polygon points are not coplanar", "点が同じ平面上にないため面にできません"},
    {"Polygon is invalid (self-intersecting?)", "輪郭が自己交差しているため面にできません"},
    {"Polygon has zero area", "面積が 0 です"},
    {"The line must run from edge to edge of the face", "面を分割するには、線を面の辺から辺まで引きます"},
    {"The line leaves the face", "線が面からはみ出しています"},
    {"The line does not divide the face", "この線では面が分かれません"},
    {"The line does not cross a face from edge to edge", "面を辺から辺まで横切る線ではありません"},
    {"Rectangle dimensions must be non-zero", "幅と奥行きは 0 にできません"},
    {"Circle radius must be positive", "半径は正の値にします"},
    {"Nothing is hidden", "非表示の物はありません（タグで隠した物はタグ一覧で表示を切り替えます）"},
    {"Components cannot be scaled", "コンポーネントは拡大縮小できません。定義の寸法を変えるか、分解してから拡大縮小します"},
    {"Scale factor must be positive", "倍率は正の値にします"},
    {"A polygon needs 3 to 256 sides", "多角形の辺の数は 3〜256 にします"},
    {"Polygon radius must be positive", "半径は正の値にします"},
    {"Grid spacings must be positive", "通り芯の間隔は正の値にします"},
    {"There are no guides", "削除するガイドがありません（通り芯は「Grid」タグで表示を切り替えるか、選択して削除します）"},
    {"Arc is flat", "円弧の膨らみが 0 です"},
    {"Arc ends coincide", "円弧の始点と終点が同じです"},
    {"Dimension points coincide", "寸法の 2 点が同じ位置です"},
    {"Text must not be empty", "文字が空です"},
    {"Name must not be empty", "名前が空です"},
    {"Colour components go from 0 to 1", "色の値は 0〜1 です（0〜255 の値は 255 で割ります）"},  // lane base523
    {"Opacity goes from 0 to 1", "不透明度は 0〜1（0〜100 %）です"},
    {"Metallic, roughness and reflectance go from 0 to 1", "金属感・粗さ・反射は 0〜1 です"},
    {"The texture size (one tile, mm)", "模様 1 枚の大きさは、0 mm より大きく 1,000,000 mm までにします"},
    {"Offset produced an invalid face", "このオフセット距離では輪郭がつぶれてしまいます"},
    {"Faces with holes cannot be offset yet", "穴のある面はまだオフセットできません"},
    {"Boolean operands must be solids", "ソリッド演算はソリッド同士でのみできます（開いた形状は穴をふさいでから）"},
    {"Select at least two solids", "ソリッドを 2 つ以上選びます"},
    {"Boolean result is empty", "演算結果が空になります（重なっていない可能性があります）"},
    {"Objects must be in the same group", "異なるグループの物はまとめられません"},
    {"Nested components are not supported yet", "コンポーネントの入れ子はまだ対応していません"},
    {"Sweep path must be a curve", "スイープの経路には線か曲線を選びます"},
    {"Loft needs at least 2 sections", "ロフトには断面を 2 つ以上選びます"},
    {"Nothing selected", "何も選択されていません"},
    {"Nothing to export", "書き出す物がありません"},
    {"Unknown parameter", "その寸法は見つかりません"},
    {"would overlap", "既にある開口と重なります。位置か大きさを変えます（穴がつながって 1 つになるのを防いでいます）"},
    {"The openings do not fit along the wall", "壁の長さに収まりません。個数・幅・間隔を小さくします"},
    {"Nothing to export: the model has no solids, rooms or grids", "書き出す物がありません（立体・室・通り芯がありません）"},
    {"No levels in the model: everything is on one storey", "レベルが無いので、全部を 1 つの階「GL」（高さ 0）に入れました"},
    {"Curved faces are written as triangles", "曲がった面は、三角形に分けて書き出しました"},
    {"visible objects without volume (lines, faces, notes) are not exported", "体積の無い物（線・面・注記）は書き出していません"},
    // docs/lanes/exchange1.md
    {"The site's latitude and longitude are the middle of the vicinity map", "敷地の緯度・経度は、付近見取図の地図の中心です（測った値ではありません）"},
    {"Levels that are not floors have no elements in them", "床の高さでないレベル（土台天端・桁天端など）には物を入れず、近い階に入れました"},
    {"Hardware whose product is not chosen is written as a place marker", "製品が未選定の金物・継手は、位置の目印として書き出しました"},
    {"The timber's species is not given", "樹種が未入力の木材があります（「樹種は未入力」と書き出しました）"},
    {"ThermalTransmittance of walls, floors and roofs is the app's reference value", "壁・床・屋根の熱貫流率は、このアプリの参考値です（正式な外皮計算ではありません）"},
    {"Fixtures, devices, pipes and cables are written by their places and lines", "衛生器具・機器・配管・配線は、位置と線だけを書き出しました（モデルに立体がありません）"},
    {"no level above it, its space is 2400 high", "上にレベルが無い室は、高さ 2400 の空間として書き出しました"},
    {"is not exported:", "書き出していない室があります（閉じていない、または、ほかの室と同じ場所）"},
    {"cannot be fitted to the roof", "屋根に合わせられない壁があります（形を直接変えた壁、または全体が屋根より上にある壁）。何も変えていません"},
    {"is not fitted to a roof", "屋根に合わせていない壁です"},
    {"A roof over an outline with slanted sides is a hip roof for now", "斜めの辺がある外周の屋根は、今は寄棟だけです（切妻・片流れは、直角の角だけの外周で作れます）"},
    {"A roof outline with slanted sides must have no inward corners yet", "斜めの辺がある外周は、へこんだ角が無い形だけです（L 字・T 字・コの字は、直角の角だけにします）"},
    {"Roof outlines must have right-angled corners only", "屋根の外周は、直角の角だけにします（斜めの辺は、まだ作れません）"},
    {"A roof outline needs at least four corners", "屋根の外周は、4 つ以上の角が要ります"},
    {"The roof outline crosses itself", "屋根の外周が自分と交わっています"},
    {"Roof pitch must be above 0", "勾配は 0 より大きく、30 寸以下にします"},
    {"Roof thickness must be at least 1", "屋根の厚さは 1 以上にします"},
    {"Roof overhangs must not be negative", "軒の出・けらばの出は 0 以上にします"},
    {"The copy would lie on the opening itself", "コピーが元の開口と同じ所になります。少し動かします"},
    {"No member or wall has both ends on crossings of the grid (nothing was changed)", "両端が通り芯の交点にある柱・梁・壁がありません（何も変えていません）"},
    {"No openings have the mark", "その符号の開口がありません"},
    {"Type names are for slabs and roofs", "種類名を付けられるのは、床と屋根です"},
    {"Nothing has the type", "その種類名の物がありません"},
    {"It has no type name: give it one first", "種類名がありません。先に種類名を付けます"},
    {"A type name is one line of at most 40 characters", "種類名は 1 行・40 文字までです"},
    {"Name the mark of the openings to change", "変える開口の符号を指定します"},
    {"Side boards: side or cut", "板の形は、側板か、ささら桁です"},
    {"A nosing is 0 to 50", "段鼻の出は 0〜50 にします"},
    {"Nothing here is pinned to a grid", "通り芯に付いている物がありません"},
    {"A canopy stands out 100 to 5000", "庇の出は 100〜5000 にします"},
    {"A canopy is 10 to 500 thick", "庇の厚さは 10〜500 にします"},
    {"A canopy goes over an opening in a wall", "庇は、壁の開口の上に付けます"},
    {"Stair shape: line or spiral", "階段の形は、折れ線か、らせんです"},
    {"A spiral stair needs its centre and the foot of its walking line", "らせん階段には、中心と歩く線の始まりの点が要ります"},
    {"A spiral stair's inside (radius less half the width) is at least 50", "らせん階段の内側（半径から幅の半分を引いた所）は 50 以上にします"},
    {"A spiral stair turns 90 to 720 degrees", "らせん階段の回る角度は 90〜720° にします"},
    {"A spiral stair has at least 3 risers", "らせん階段は 3 段以上にします"},
    {"This outline has no parallel opposite sides: choose the gable sides", "この外周には向かい合う平行な辺がありません。妻の辺を選びます"},
    {"A gable side is a number of a side of the outline", "妻の辺は、外周の辺の番号で入れます"},
    {"A gable roof needs sides that are not gables", "切妻には、妻でない辺（軒の辺）が要ります"},
    {"A gable or shed roof over an outline with slanted sides needs one with no inward corners yet", "斜めの辺がある外周の切妻・片流れは、まだへこんだ角の無い形だけです（寄棟ならへこんだ角があっても作れます）"},
    {"A roof outline with slanted sides may have at most four inward corners", "斜めの辺がある外周（辺ごとの勾配・出を入れた外周も）のへこんだ角は 4 つまでです"},
    {"This outline has no wing ends to make gables of: choose the gable sides", "この外周では、妻にする辺（建物の翼の先の辺）が決まりません。妻の辺を選びます"},
    {"A balcony goes on a wall made by the wall tool", "バルコニーは、壁ツールで描いた壁に付けます"},
    {"The middle of a balcony is within its wall's length", "バルコニーの真ん中は、壁の長さの中にします"},
    {"A balcony is 300 to 20000 wide", "バルコニーの幅は 300〜20000 にします"},
    {"A balcony stands out 300 to 5000", "バルコニーの出は 300〜5000 にします"},
    {"A balcony's floor is 50 to 500 thick", "バルコニーの床の厚さは 50〜500 にします"},
    {"A balcony's rail: wall, bars or none", "バルコニーの手すりは、腰壁・手すり・なしのどれかです"},
    {"A balcony's rail is 300 to 2000 high", "バルコニーの手すりの高さは 300〜2000 にします"},
    {"It is not a balcony", "バルコニーではありません"},
    {"Its sizes are not kept: make the balcony again", "大きさが残っていません。バルコニーを付け直します"},
    {"The balcony could not be built", "バルコニーの形を作れませんでした"},
    {"A balcony has no posts or 2 to 6", "バルコニーの柱は、なしか 2〜6 本にします"},
    {"No fitting type of that name is registered", "その名前の建具の型は登録されていません"},
    {"A fitting type is a door or a window, not none", "建具の型は、扉か窓にします（「なし」は登録できません）"},
    {"A fitting type's name is one line of at most 40 characters", "建具の型の名前は、1 行・40 文字までにします"},
    {"A balcony goes round the corner at the wall's start or end", "バルコニーが角を回るのは、壁の描き始めの端か描き終わりの端です"},
    {"No wall meets this wall at that end: the balcony cannot go round the corner", "この壁のその端には角でつながる壁が無いので、バルコニーは角を回れません"},
    {"A balcony goes round an outer corner only", "バルコニーが回れるのは外の角だけです（付ける面を反対にしてみます）"},
    {"A balcony round a corner needs 300 or more along its wall up to the corner", "角を回るバルコニーは、角まで壁に沿って 300 以上要ります（壁の上の位置か幅を直します）"},
    {"A balcony goes 300 to 20000 round the corner", "角を回った先の長さは 300〜20000 にします"},
    {"A balcony's posts are 50 to 500 square and fit under its front", "バルコニーの柱は 50〜500 角で、先の辺の下に収まる大きさにします"},
    {"A balcony's posts need a floor below it to stand on", "バルコニーの柱を立てる下の階（レベル）がありません"},
    {"A room's part for the floor area ratio is one of the listed codes", "容積率の区分は、一覧にある物から選びます"},
    {"A side against a wall is a number of a side of the outline", "壁に付く辺は、外周の辺の番号で入れます"},
    {"A roof needs sides that are eaves (not gables, not against walls)", "屋根には、軒の辺（妻でも、壁に付く辺でもない辺）が要ります"},
    {"No walls standing higher than this roof enclose a storey: there is nothing to cut it by",
     "この屋根より上まで立つ壁で囲まれた所（上の階）が見つかりません。上の階の壁を閉じた形に描いてから、もう一度押します"},
    {"Nothing stands higher within this roof's outline: there is nothing to cut",
     "この屋根の外周の中に、上の階が入っていません（切る所がありません）"},
    {"The whole roof lies under what stands higher: nothing would be left", "屋根が全部、上の階の下にあります（切ると何も残りません）"},
    {"No other roof runs into this roof: there is nothing to join it with",
     "この屋根に当たっているほかの屋根がありません（軒の下を通るだけの屋根は、取り合わせる所がありません）"},
    {"does not run into the other roofs: there is nothing to join", "は、ほかの屋根に当たっていません（取り合わせる所がありません）"},
    {"These roofs do not run into each other: there is nothing to join", "屋根どうしが当たっていません（取り合わせる所がありません）"},
    {"A roof lies wholly inside the building under another roof: nothing of it would be left",
     "屋根が全部、ほかの屋根の建物の中にあります（取り合わせると何も残りません）"},
    {"Roofs could not be joined", "屋根を取り合わせられませんでした"},
    {"These roofs are not joined to other roofs", "この屋根は、ほかの屋根と取り合わせてありません"},
    {"Choose the roofs to join", "取り合わせる屋根を選びます"},
    {"The roof has no side against a wall: there is nowhere to put a flashing",
     "この屋根には、壁に付く辺も、ほかの屋根の屋根面に当たる谷もありません（雨押さえ・谷板金を付ける所がありません。"
     "先に「壁に付く辺」を入れるか、上の階の形で切ります。谷板金は、取り合わせた低い方の屋根に付けます）"},
    {"Nothing of the roof is left at its sides against walls: there is nowhere to put a flashing",
     "壁に付く辺の所に、屋根が残っていません（雨押さえを付ける所がありません）"},
    {"The flashing's upstand must be between 10 and 1000 mm", "雨押さえの立上りは、10 から 1000 mm の間で入れます"},
    {"The flashing's width on the roof must be between 10 and 1000 mm", "雨押さえの幅は、10 から 1000 mm の間で入れます"},
    {"The flashing's upstand is too high for a roof this thin", "この厚さの屋根には、雨押さえの立上りが高すぎます"},
    {"The flashing could not be made", "雨押さえを作れませんでした"},
    {"This roof has no flashing", "この屋根に雨押さえはありません"},
    {"A hole in a roof outline needs at least three corners and must enclose something", "屋根の外周の穴は、角が 3 つ以上で、中に広さが要ります"},
    {"Two corners of a hole in the roof outline coincide", "屋根の外周の穴の角が、同じ所に 2 つあります"},
    {"A hole in a roof outline lies within the outline", "屋根の外周の穴は、外周の中に入れます"},
    {"The roof could not be built round the holes in its outline: ", "穴（上の階）のまわりの屋根を作れませんでした: "},
    {"The roof round the holes in its outline does not stay one solid: the holes must lie apart, within the roof",
     "穴（上の階）で屋根が 1 つの立体になりません。穴どうしを離し、屋根の中に入れます"},
    {"A part left by the cut has none of the roof's own sides: it has no eaves to rise from",
     "切った後に、元の屋根の辺が 1 つも残らない部分ができます（軒が無く、屋根面を作れません）"},
    {"Only strips too narrow for a roof would be left", "切ると、屋根にならない細い帯（幅 150 未満）しか残りません"},
    {"A part left by the cut cannot be roofed: ", "切った後の部分を屋根にできません: "},
    {"The roof outline could not be cut", "屋根の外周を切り取れませんでした"},
    {"A side's pitch is for a number of a side of the outline", "辺ごとの勾配は、外周の辺の番号で入れます"},
    {"A side's pitch must be above 0 and at most 30 (rise per 10 of run)", "辺ごとの勾配は、0 より大きく 30 以下にします"},
    {"A side's overhang is for a number of a side of the outline", "辺ごとの出は、外周の辺の番号で入れます"},
    {"A part of the outline has only gable sides: choose other gable sides", "外周の一部が妻の辺だけになります。妻の辺を選び直します"},
    {"The roof outline could not be cut into convex parts", "屋根の外周を、出っ張った形に分けられませんでした"},
    {"Riser boards are for a stair of tread boards", "蹴込み板は、形が「踏板」の階段に付けられます"},
    {"A riser board is 5 to 60 thick", "蹴込み板の厚さは 5〜60 にします"},
    {"Newel posts stand with side boards", "親柱は、側板（ささら桁）といっしょに付けます"},
    {"A newel post is 60 to 240 square", "親柱は 60〜240 角にします"},
    {"Side boards inside the width: none", "幅の内に取る側板は、なし・左・右・両側のどれかです"},  // lane stairrail1
    {"Side boards inside the width are not for a spiral stair", "らせん階段の側板は、幅の内には取れません"},
    {"The side boards leave nothing of a tread", "側板が厚すぎて、段板の幅が残りません"},
    {"Balusters: none", "手すり子は、なし・左・右・両側から選びます"},
    {"Balusters are not made on a spiral stair", "らせん階段の手すり子は、まだ作れません"},
    {"Balusters stand under a handrail", "手すり子は、手すりのある側に付けます"},
    {"Balusters are 60 to 1000 apart", "手すり子の間隔は 60〜1000 にします（0 は 1 段に 1 本）"},
    {"Balusters stand from a tread", "手すり子の段の範囲は、下の段から上の段の順に入れます"},
    {"A baluster is 15 to 90 square", "手すり子は 15〜90 角にします"},
    {"A baluster could not be built", "手すり子を作れませんでした"},
    {"A newel post could not be built", "親柱を作れませんでした"},
    {"The stair has no side there for balusters", "その側には、手すり子を付ける段の縁がありません"},
    {"A wall goes along both sides of the stair", "階段の両側に壁があります。手すりは壁で受けられるので、手すり子は要りません"},
    {"Side boards: none, left, right or both", "側板は、なし・左・右・両側のどれかです"},
    {"A side board is 15 to 100 thick", "側板の厚さは 15〜100 にします"},
    {"A side board could not be built", "側板を作れませんでした"},
    {"The copied opening is no longer there", "コピーした開口がもうありません（消した・ふさいだ）。もう一度コピーします"},
    {"Click on a wall to paste the opening into", "開口を貼る壁の上をクリックします（壁ツールで描いた壁）"},
    {"Only openings in a vertical face can be copied", "コピーできるのは、壁の縦の面の開口だけです"},
    {"No rooms to make ceilings for", "天井を作る室がありません"},
    {"No room has a ceiling height and an outline within its walls", "天井高が入っていて、壁の面の内側の形が分かる室がありません。何も変えていません"},
    {"There are several grids", "通り芯が 2 つ以上あります。付ける通り芯を選びます"},
    {"There is no grid to pin to", "付ける通り芯がありません"},
    {"No members to pin", "通り芯に付ける柱・梁がありません"},
    {"No member has both ends on crossings", "両端が通り芯の交点にある柱・梁がありません。何も変えていません"},
    {"Walls already stand on", "写す先の階に、もう壁があります（写すと二重になります）。何も変えていません"},
    {"to copy", "写す元の階に、写す物がありません"},
    {"The two levels are at one height", "2 つのレベルが同じ高さです"},
    {"A finish is at most 60 characters", "仕上げ・用途は 60 字までにします"},
    {"A finish is one line", "仕上げ・用途は 1 行で入れます"},
    {"A ceiling height is 1000 to 10000", "天井高は 1000〜10000 にします（0 は「入れない」）"},
    {"Not a room made by the room tool", "室ツールで置いた室ではありません"},
    {"A mark is at most 40 and a product number 120 characters", "符号は 40 字まで、品番は 120 字までにします"},
    {"A mark or a product number is one line", "符号・品番は 1 行で入れます"},
    {"Handrail: none, left, right or both", "手すりは、なし・左・右・両側から選びます"},
    {"A handrail is 600 to 1200 above the treads", "手すりの高さは 600〜1200 にします"},
    {"A stair turns at right angles only", "階段の曲がり角は、直角だけにします（斜めの曲がりは、まだ作れません）"},
    {"of the stair's line is shorter than the turns", "階段の線の、曲がり角の間（または端までの間）が短すぎます。折り返しの間は、階段の幅以上にします"},
    {"This line needs at least", "段数が足りません（曲がり角の段と、直の部分ごとに 1 段ずつが要ります）。段数を増やすか、自動にします"},
    {"This line has no straight part", "直の部分がありません。段数を減らすか、線を長くします"},
    {"A stair needs a line", "階段の線は、上がり始めと上がりきった所の 2 点以上が要ります"},
    {"A stair is at least 300 wide", "階段の幅は 300 以上にします"},
    {"A stair climbs at least 100", "上がる高さは 100 以上にします"},
    {"The riser limit is at least 50", "蹴上の上限は 50 以上にします"},
    {"The number of risers is 0", "段数は 0（自動）から 200 までにします"},
    {"A turn is cut into 1", "曲がり角は、踊り場か 2〜6 段回りにします"},
    {"The tread thickness is at least 5", "踏板の厚さは 5 以上にします"},
    {"A block stair's thickness is less than its riser", "段々の塊の階段では、厚さを蹴上より小さくします"},
    {"The stair could not be built", "階段の立体を作れませんでした"},
    {"No floor made by the slab tool lies over the top of this stair", "この階段を上がりきった高さに、床ツールで作った床がありません"},
    {"does not lie over the stair where it needs headroom", "その床は、この階段の上（頭の上が低くなる所）にありません。何も変えていません"},
    {"is not a floor made by the slab tool", "床ツールで作った床ではありません（または形を直接変えた床です）。何も変えていません"},
    {"No floor is opened for this stair", "この階段のためにあけた床の開口はありません"},
    {"is not a stair made by the stair tool", "階段ツールで作った階段ではありません"},
    {"was reshaped by hand: its stair sizes", "形を直接変えた階段です。段数などは、もう変えられません"},
    {"was tilted or scaled: its stair sizes", "傾けた（または拡大した）階段です。段数などは、もう変えられません"},
    {"was reshaped by hand: its roof sizes", "形を直接変えた屋根です。勾配などは、もう変えられません"},
    {"was tilted or scaled: its roof sizes", "傾けた（または拡大した）屋根です。勾配などは、もう変えられません"},
    {"No walls made by the wall tool stand at this height", "この高さに、壁ツールで描いた壁がありません（階を選び直すか、壁を描きます）"},
    {"Not enclosed by walls here", "ここは壁で閉じていません"},
    {"is already here", "ここには、もう室があります"},
    {"Shares its region with room", "ほかの室と同じ場所にあります（仕切りの壁がなくなった可能性があります）"},
    {"The opening would not move", "壁の厚さの向きには動かせません。壁に沿って、または上下に動かします"},
    {"Only openings in a vertical face can be moved this way", "縦の面にあけた開口だけ、この方法で動かせます"},
    {"The opening does not fit on the wall there", "その位置では壁からはみ出します。壁の内側寄りに置くか、幅を小さくします"},
    {"The openings are taller than the wall", "腰の高さ＋開口の高さが壁の高さを超えています"},
    {"Openings go into a vertical face", "開口は壁の縦の面に入れます"},
    {"No face of this object faces that way", "その向きの面がありません"},
    {"The opening did not cut the wall", "壁を貫通できませんでした"},
    {"Opening sizes must be positive", "開口の幅・高さは正の値、腰は 0 以上にします"},
    {"This object has no rectangular openings", "この物には開口がありません"},
    {"This object has no openings", "この物には開口がありません"},
    {"Unknown wall type", "壁の仕様が分かりません（外壁 サイディング・金属・ラスモルタル、内壁 石膏ボード）"},
    {"Core width must be 30 to 300 mm", "柱の幅は 30〜300 mm で指定します"},
    {"Unknown fitting type", "建具の種類が分かりません（窓・片開き・両開き・片引き・引違い・両引き・なし）"},
    {"Unknown fitting field", "建具の指定に知らない項目があります"},
    {"hinge is left|right and swing in|out", "片開きの吊元は左か右、開く向きは内か外です"},
    {"slide is left|right", "片引きの引く向きは左か右です"},
    {"swing is in|out", "開く向きは内か外です"},
    {"A slab needs at least three corners", "床には角が 3 つ以上必要です"},
    {"The slab outline has no area", "床の輪郭の面積が 0 です"},
    {"Slab thickness must be positive", "床の厚さは正の値にします"},
    {"This edge is a corner of the shape", "この辺は形の角なので消せません（形が壊れるため）。部材ごと消すには面をクリックします"},
    {"This line cannot be erased on its own", "この線だけは消せません（面を分けた線ではないか、後の編集がこの線に頼っています）"},
    {"The other part of this face is gone", "分けたもう片方の面が押し出し・削除されているため、一枚に戻せません"},
    {"Only flat faces of an open shape can be pushed/pulled into a volume",
     "開いた形状でプッシュ/プルして体積にできるのは平らな面だけです（この面は曲面です）"},
    {"No volume can be made from this face", "この面からは体積を作れません"},
    {"No closed volume can be made from this face", "この面からは閉じた体積を作れません"},
    {"A hole is not flat", "平らでない穴は一枚の面でふさげません"},
    {"There are no holes to fill", "ふさぐ穴がありません"},
    {"Select an open shape", "穴をふさぐ開いた形状（面を消したもの）を選びます"},
    {"Solids always face outwards", "ソリッドの面はいつも外向きです。反転できるのは開いた形状と単独の面です"},
    {"Nothing would be left", "すべての面は消せません（部材ごと消すには部材を選んで削除）"},
    {"Only faces of solids and open shells", "面だけを消せるのはソリッドと開いた形状です"},
    {"is not a solid", "ソリッドではありません（開いた形状は 編集 > 穴をふさぐ でソリッドに戻せます）"},
    {"is locked", "ロックされています（右クリック > ロック解除 で編集できます）"},
    {"Not an image", "画像を読み込めませんでした"},
    {"Object not found", "対象が見つかりません"},
};

bool hasJapanese(const QString& s) {
  for (const QChar c : s) {
    if (c.unicode() >= 0x3040) return true;
  }
  return false;
}

QString cannotBeDone() { return QObject::tr("いまの選び方や値では、この操作はできません"); }

// What is still English after the table (the core says over 800 things in English): not for the person. In the middle of a
// Japanese sentence it is left out; alone, a plain word that it cannot be done stands for it. The names and paths a person
// gave (in 「」, or with a / in them) stay. The whole goes to the log of recent actions, for the bug report.
QString withoutEnglish(const QString& text) {
  static const QRegularExpression run(QStringLiteral("[\\x20-\\x7e]+"));
  static const QRegularExpression sentence(QStringLiteral("[A-Za-z][A-Za-z'-]*(?: [a-z'(][A-Za-z'),;-]*){2,}|: ?[A-Z][a-z]+ [a-z]+"));
  QString out;
  int at = 0;
  bool dropped = false;
  for (auto it = run.globalMatch(text); it.hasNext();) {
    const auto m = it.next();
    out += text.mid(at, m.capturedStart() - at);
    at = static_cast<int>(m.capturedEnd());
    const QString words = m.captured();
    const bool named = out.endsWith(QStringLiteral("「")) || out.endsWith(QStringLiteral("『")) || words.contains(QLatin1Char('/')) || words.contains(QLatin1Char('\\'));
    if (named || !sentence.match(words).hasMatch()) out += words;
    else dropped = true;
  }
  if (!dropped) return text;
  out += text.mid(at);
  static const QRegularExpression colon(QStringLiteral("[:：] *(?=（|$)"));
  out.remove(colon);
  return out.trimmed();
}

}  // namespace

QString userMessage(const QString& text) {
  QString out = withoutAiWords(withPartNames(text));
  bool known = false;
  // docs/262: which opening it runs into, in Japanese as a whole ("The opening would overlap opening 2").
  static const QRegularExpression overlap(QStringLiteral("The opening would overlap opening (\\d+)"));
  if (out.contains(overlap)) {
    out.replace(overlap, QObject::tr("開口 \\1 と重なります。位置か大きさを変えます（穴がつながって 1 つになるのを防いでいます）"));
    known = true;
  }
  for (const Entry& e : kEntries) {
    if (known) break;
    const QString core = QString::fromUtf8(e.core);
    if (out.contains(core)) {
      // docs/lanes/uxreview1.md: the core ends before the sentence does, the Japanese says the whole of it: the English left
      // over behind it ("… (with deleted faces) to fill") is dropped. A name or a number after a colon or in quotes stays.
      static const QRegularExpression rest(QStringLiteral("^(?:[;,]| \\(| [a-z])[\\x20-\\x7e]*$"));
      if (const int at = out.indexOf(core); rest.match(out.mid(at + core.size())).hasMatch()) out.truncate(at + core.size());
      if (const int at = out.indexOf(core); at > 0 && (out.left(at) == QStringLiteral("The object ") || out.left(at) == QStringLiteral("The result ")))
        out.remove(0, at);
      out.replace(core, QObject::tr(e.user));
      known = true;
      break;
    }
  }
  // Recipe step prefix ("Step 2: ...") -> which step failed.
  static const QRegularExpression step(QStringLiteral("Step (\\d+): "));
  out.replace(step, QObject::tr("手順 \\1 で: "));
  if (!known && !hasJapanese(text) && text.contains(QRegularExpression(QStringLiteral("[A-Za-z]{3}")))) {
    noteActivity(QStringLiteral("refused: ") + text);  // lane uifuzz1
    out = cannotBeDone();
  } else if (const QString plain = withoutEnglish(out); plain != out) {
    noteActivity(QStringLiteral("refused: ") + text);
    out = hasJapanese(plain) ? plain : cannotBeDone();
  }
  // Where it is, said in the English left out: kept.
  static const QRegularExpression place(QStringLiteral("\\(-?[0-9.]+, -?[0-9.]+(?:, -?[0-9.]+)?\\)"));
  if (const auto at = place.match(text); at.hasMatch() && !out.contains(at.captured()))
    out += QObject::tr("（場所 %1）").arg(at.captured());
  if (known || !hasJapanese(text)) {
    if (!out.contains(QObject::tr("モデルは変更されていません"))) {
      out += QObject::tr("（モデルは変更されていません）");
    }
  }
  return out;
}

QString reasonWords(const QString& text) {
  return userMessage(text).remove(QObject::tr("（モデルは変更されていません）"));
}

QString kernelReason(const QString& text) {
  const QString said = reasonWords(text);
  return said.isEmpty() || said == cannotBeDone() ? QString() : QStringLiteral("： ") + said;
}

QString sheetNote(const std::string& note) {
  const QString text = QString::fromStdString(note);
  static const QRegularExpression fits(QStringLiteral("^The (drawing and its tables|drawings?|table) do(?:es)? not fit on ([A-Za-z0-9]+)"));
  if (const auto m = fits.match(text); m.hasMatch())
    return (m.captured(1) == QStringLiteral("table") ? QObject::tr("表が %1 の紙に入りきらず、枠からはみ出します") :
            QObject::tr("この縮尺では、図面が %1 の紙に入りきりません。縮尺を小さくするか、紙を大きくします")).arg(m.captured(2));
  if (text.startsWith(QStringLiteral("Hidden lines could not"))) return QObject::tr("隠れる線を計算できない所があり、隠れるはずの線も出ています");
  if (text.startsWith(QStringLiteral("Road clearance could not"))) return QObject::tr("道路斜線の余裕を計算できませんでした");
  return withoutAiWords(text);
}

}  // namespace sbr::app
