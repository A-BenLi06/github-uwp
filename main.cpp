#include "pch.h"
#include <winrt/Windows.UI.Xaml.Input.h>
#include <memory>
#include "github.h"
#include "forms.h"
#include "p4_logic.h"
#include <winrt/Windows.Storage.Pickers.h>
#include "fluent.h"
#include "markdown.h"
#include "device_flow.h"
#include "p1_logic.h"
#include <map>
#include <winrt/Windows.UI.Xaml.Documents.h>
#include <winrt/Windows.System.Profile.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.ApplicationModel.Background.h>

TextBlock label(S s,double size=14,bool bold=false) {
    TextBlock t;
    t.Text(s);
    t.FontSize(size);
    t.TextWrapping(TextWrapping::Wrap);
    if(bold) t.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
    return t;
}
StackPanel stack(bool horizontal=false){
    StackPanel p;
    if(horizontal) p.Orientation(Orientation::Horizontal);
    return p;
}
void append(Panel p,UIElement e){p.Children().Append(e);}
Button button(S name,Action fn,bool flat=false){
    Button b;
    if(flat&&fluent::supported()){
        if(auto style=fluent::reveal())b.Style(style);
    }
    b.Content(box_value(name));
    b.MinHeight(40);
    if(flat) b.Background(SolidColorBrush(Windows::UI::Colors::Transparent()));
    b.Click([fn](auto&&,auto&&){fn();});
    return b;
}
Button icon(Symbol symbol,S name,Action fn){
    auto b=button(name,fn,true);
    b.Content(SymbolIcon(symbol));
    b.Padding({0,0,0,0});
    b.HorizontalContentAlignment(HorizontalAlignment::Center);
    b.VerticalContentAlignment(VerticalAlignment::Center);
    b.Width(48);
    b.Height(48);
    Automation::AutomationProperties::SetName(b,name);
    ToolTipService::SetToolTip(b,box_value(name));
    return b;
}
StackPanel brandPanel(TextBlock* caption=nullptr){
    auto panel=stack(true);
    panel.VerticalAlignment(VerticalAlignment::Center);
    panel.HorizontalAlignment(HorizontalAlignment::Left);
    panel.Margin({8,12,0,12});
    Border tile;
    tile.Width(32);
    tile.Height(32);
    tile.Background(SolidColorBrush(Windows::UI::Color{255,22,75,65}));
    Image logo;
    logo.Source(Imaging::BitmapImage(Uri(L"ms-appx:///Assets/Icon.png")));
    tile.Child(logo);
    append(panel,tile);
    auto name=label(L"Branch",20,true);
    if(caption)*caption=name;
    name.VerticalAlignment(VerticalAlignment::Center);
    name.Margin({10,0,0,0});
    append(panel,name);
    return panel;
}
void launchSite(S server,S path){
    if(!server.empty()&&p2::host(server)==server)
        Windows::System::Launcher::LaunchUriAsync(Uri(L"https://"+server+path));
}
struct App : ApplicationT<App> {
    Api api;
    void browse(S url){
        if(std::wstring_view(url).starts_with(api.web()+L"/"))Windows::System::Launcher::LaunchUriAsync(Uri(url));
    }
    #include "links.h"
    SplitView split{nullptr};
    NavigationView modern{nullptr};
    std::vector<NavigationViewItem> destinations;
#ifdef BRANCH_TEST_LIGHT
    App(){RequestedTheme(ApplicationTheme::Light);}
#endif
    ListView list{nullptr},nav{nullptr};
    TextBlock heading{nullptr};
    ProgressBar loading{nullptr};
    Button previous{nullptr};
    std::vector<Route> history;
    int generation=0;
    bool wide=false,modal=false;
    bool highContrast=false;
    std::map<std::wstring,uint32_t> anchors;
    std::vector<Route> tabs{
        {L"home",L"主页"},{L"inbox",L"通知"},{L"explore",L"探索"},
        {L"search",L"搜索"},{L"me",L"我的"}
    };
    void ensureWindow(){
        auto window=Window::Current();
        if(window.Content()){window.Activate();return;}
        // A timer can activate the app without a foreground window.
        split=SplitView();list=ListView();nav=ListView();loading=ProgressBar();
        using namespace Windows::UI::ViewManagement;
        highContrast=AccessibilitySettings().HighContrast();
        bool phone=Windows::System::Profile::AnalyticsInfo::VersionInfo().DeviceFamily()==L"Windows.Mobile";
#ifdef BRANCH_TEST_PHONE
        phone=true;
#endif
        if(phone)ApplicationView::GetForCurrentView().SetDesiredBoundsMode(ApplicationViewBoundsMode::UseVisible);
        Grid root;
        if(!fluent::supported())root.Background(SolidColorBrush(ActualThemeFallback()));
        RowDefinition top;
        top.Height({48,GridUnitType::Pixel});
        root.RowDefinitions().Append(top);
        root.RowDefinitions().Append(RowDefinition());
        Grid bar=fluent::toolbar();
        auto left=stack(true);
        append(left,icon(Symbol::GlobalNavigationButton,L"导航",[this]{
            if(modern)modern.IsPaneOpen(!modern.IsPaneOpen());
            else split.IsPaneOpen(!split.IsPaneOpen());
        }));
        previous=icon(Symbol::Back,L"返回",[this]{back();});
        append(left,previous);
        left.HorizontalAlignment(HorizontalAlignment::Left);
        append(bar,left);
        heading=label(L"",19,true);
        heading.TextWrapping(TextWrapping::NoWrap);
        heading.TextTrimming(TextTrimming::CharacterEllipsis);
        heading.VerticalAlignment(VerticalAlignment::Center);
        auto adaptHeader=[this,phone](double width){
            bool systemBack=phone&&width<600;
            previous.Visibility(systemBack?Visibility::Collapsed:Visibility::Visible);
            heading.Margin({systemBack?56.:104.,0,100,0});
            heading.FontSize(width<400?17:19);
        };
        adaptHeader(window.Bounds().Width);
        window.SizeChanged([adaptHeader](auto&&,auto args){adaptHeader(args.Size().Width);});
        append(bar,heading);
        auto right=stack(true);
        right.HorizontalAlignment(HorizontalAlignment::Right);
        append(right,icon(Symbol::Find,L"搜索",[this]{go(tabs[3]);}));
        append(right,icon(Symbol::Refresh,L"刷新",[this]{render();}));
        append(bar,right);
        append(root,bar);
        loading.Background(SolidColorBrush(Windows::UI::Colors::Transparent()));
        loading.VerticalAlignment(VerticalAlignment::Bottom);
        append(root,loading);
        list.SelectionMode(ListViewSelectionMode::None);
        list.IsItemClickEnabled(false);
        list.MaxWidth(960);
        list.HorizontalAlignment(HorizontalAlignment::Stretch);
        if(fluent::supported())setupFluent(root);
        else setupClassic(root,window);
        SystemNavigationManager::GetForCurrentView().BackRequested([this](auto&&,auto args){
            if(!modal && (history.size()>1 || overlayOpen())){args.Handled(true);back();}
        });
#ifdef BRANCH_TEST_PHONE
        root.Width(360);
        root.Height(640);
        adaptHeader(360);
        wide=false;
        split.DisplayMode(SplitViewDisplayMode::Overlay);
        split.IsPaneOpen(false);
#endif
        window.Content(root);
        window.Activate();
    }
    void setupFluent(Grid root){
        modern=fluent::navigation();
        Grid::SetRow(modern,1);
        // The stock header hides its entire content in compact mode.
        auto header=Markup::XamlReader::Load(LR"(
            <NavigationViewItemHeader xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
                <NavigationViewItemHeader.Template>
                    <ControlTemplate TargetType="NavigationViewItemHeader">
                        <ContentPresenter Content="{TemplateBinding Content}" HorizontalAlignment="Left"/>
                    </ControlTemplate>
                </NavigationViewItemHeader.Template>
            </NavigationViewItemHeader>)").as<NavigationViewItemHeader>();
        TextBlock caption{nullptr};
        header.Content(brandPanel(&caption));
        modern.MenuItems().Append(header);
        // NavigationView can reserve space again for its hidden toggle after resizing.
        // Align the menu host, leaving the scrolling items and their hit targets together.
        header.Loaded([](Windows::Foundation::IInspectable const& sender,auto&&){
            for(auto p=sender.as<DependencyObject>();p;p=VisualTreeHelper::GetParent(p)){
                auto host=p.try_as<FrameworkElement>();
                if(!host||host.Name()!=L"MenuItemsHost")continue;
                auto parent=VisualTreeHelper::GetParent(host).try_as<Grid>();
                if(!parent||parent.Name()!=L"PaneContentGrid")break;
                auto align=[](FrameworkElement const& menu){
                    auto container=VisualTreeHelper::GetParent(menu).try_as<Grid>();
                    if(!container)return;
                    auto margin=menu.Margin();
                    auto top=menu.TransformToVisual(container).TransformPoint({0,0}).Y;
                    if(std::abs(top)>0.5&&std::abs(top)<=64){
                        margin.Top=std::clamp(margin.Top-top,-64.,0.);
                        if(margin.Top==menu.Margin().Top)return;
                        menu.Margin(margin);
                    }
                };
                align(host);
                host.SizeChanged([align](Windows::Foundation::IInspectable const& menu,auto&&){align(menu.as<FrameworkElement>());});
                break;
            }
        });
        auto syncBrand=[caption](DependencyObject const& sender,DependencyProperty const&){
            caption.Visibility(sender.as<NavigationView>().IsPaneOpen()?Visibility::Visible:Visibility::Collapsed);
        };
        modern.RegisterPropertyChangedCallback(NavigationView::IsPaneOpenProperty(),syncBrand);
        syncBrand(modern,NavigationView::IsPaneOpenProperty());
        for(size_t i=0;i<tabs.size();++i){
            NavigationViewItem item;
            item.Content(box_value(tabs[i].title));
            item.Icon(SymbolIcon(symbols[i]));
            Automation::AutomationProperties::SetName(item,tabs[i].title);
            destinations.push_back(item);
            modern.MenuItems().Append(item);
        }
        modern.ItemInvoked([this](auto&&,NavigationViewItemInvokedEventArgs args){
            auto title=unbox_value_or<S>(args.InvokedItem(),L"");
            for(auto r:tabs)if(r.title==title){
                history.clear();
                go(r);
                break;
            }
        });
        auto surface=Markup::XamlReader::Load(LR"(<Grid xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
            Background="{ThemeResource ApplicationPageBackgroundThemeBrush}"/>)").as<Grid>();
        append(surface,list);
        modern.Content(surface);
        append(root,modern);
    }
    Symbol symbols[5]={Symbol::Home,Symbol::Mail,Symbol::World,Symbol::Find,Symbol::Contact};
    void setupClassic(Grid root,Window window){
        Grid::SetRow(split,1);
        split.OpenPaneLength(224);
        split.CompactPaneLength(48);
        auto pane=stack();
        auto brand=brandPanel();
        append(pane,brand);
        int i=0;
        for(auto r:tabs){
            auto row=stack(true);
            SymbolIcon glyph(symbols[i++]);
            glyph.Width(48);
            append(row,glyph);
            append(row,label(r.title,16));
            ListViewItem item;
            item.Padding({0,0,0,0});
            item.Height(48);
            item.Content(row);
            Automation::AutomationProperties::SetName(item,r.title);
            nav.Items().Append(item);
        }
        nav.IsItemClickEnabled(true);
        nav.ItemClick([this](auto&&,ItemClickEventArgs args){
            uint32_t idx;
            auto clicked=args.ClickedItem();
            if(!nav.Items().IndexOf(clicked,idx)){
                for(idx=0;idx<nav.Items().Size();++idx)
                    if(nav.Items().GetAt(idx).as<ListViewItem>().Content()==clicked)break;
            }
            if(idx<tabs.size()){
                history.clear();
                go(tabs[idx]);
            }
        });
        append(pane,nav);
        ScrollViewer rail;
        rail.HorizontalScrollMode(ScrollMode::Disabled);
        rail.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        rail.Content(pane);
        split.Pane(rail);
        split.Content(list);
        append(root,split);
        auto resize=[this](double width){
            wide=width>=820;
            split.OpenPaneLength((std::min)(width-48.,224.));
            split.DisplayMode(wide?SplitViewDisplayMode::CompactInline:SplitViewDisplayMode::Overlay);
            split.IsPaneOpen(wide);
        };
        resize(window.Bounds().Width);
        window.SizeChanged([this,resize](auto&&,auto args){
            auto width=args.Size().Width;
            if(wide!=(width>=820))resize(width);
            else if(width>=160)split.OpenPaneLength((std::min)(width-48.,224.));
        });
    }
    bool overlayOpen(){
        return modern ? modern.DisplayMode()!=NavigationViewDisplayMode::Expanded && modern.IsPaneOpen()
                      : !wide && split.IsPaneOpen();
    }
    void closeOverlay(){
        if(modern)modern.IsPaneOpen(false);
        else split.IsPaneOpen(false);
    }
    Windows::UI::Color ActualThemeFallback(){
        return RequestedTheme()==ApplicationTheme::Dark?Windows::UI::Colors::Black():Windows::UI::Colors::White();
    }
    void go(Route r){
        if(!history.empty()&&history.back().kind==L"device")history.pop_back();
        if(overlayOpen())closeOverlay();
        history.push_back(r);
        render();
    }
    void back(){
        if(overlayOpen()){closeOverlay();return;}
        if(history.size()>1){history.pop_back();render();}
    }
    Action link(Route r){return [this,r]{go(r);};}
    void add(UIElement content){
        ListViewItem item;
        item.HorizontalContentAlignment(HorizontalAlignment::Stretch);
        item.MinHeight(0);
        item.Padding({0,0,0,0});
        item.Content(content);
        list.Items().Append(item);
    }
    void note(S text,double size=14,bool strong=false,bool code=false){
        auto t=label(text,size,strong);
        t.Margin({20,strong?16.:6.,20,6});
        t.IsTextSelectionEnabled(true);
        if(code)t.FontFamily(FontFamily(L"Consolas"));
        add(t);
    }
    void row(S title,S subtitle,Action fn,Symbol sym=Symbol::Forward,S avatar=L""){
        auto b=button(title,fn,true);
        b.HorizontalAlignment(HorizontalAlignment::Stretch);
        b.HorizontalContentAlignment(HorizontalAlignment::Stretch);
        b.Padding({16,10,16,10});
        Grid g;
        SymbolIcon glyph(sym);
        glyph.HorizontalAlignment(HorizontalAlignment::Left);
        glyph.Width(32);
        glyph.Opacity(.78);
        append(g,glyph);
        if(!api.offlineOnly&&std::wstring_view(avatar).starts_with(L"https://avatars.githubusercontent.com/")){
            Shapes::Ellipse picture;
            picture.Width(32);picture.Height(32);
            picture.HorizontalAlignment(HorizontalAlignment::Left);
            ImageBrush brush;
            Imaging::BitmapImage bitmap;
            bitmap.DecodePixelWidth(72);
            // Keep the local glyph until a decoded image is actually available.
            bitmap.ImageOpened([glyph](auto&&,auto&&){glyph.Visibility(Visibility::Collapsed);});
            bitmap.ImageFailed([glyph](auto&&,auto&&){glyph.Visibility(Visibility::Visible);});
            brush.ImageSource(bitmap);
            picture.Fill(brush);
            append(g,picture);
            bitmap.UriSource(Uri(avatar+(std::wstring_view(avatar).find('?')==std::wstring_view::npos?L"?s=72":L"&s=72")));
        }
        auto lines=stack();
        lines.Margin({44,0,0,0});
        append(lines,label(title,16,true));
        if(!subtitle.empty()){
            auto meta=label(subtitle);
            meta.Opacity(.72);
            meta.Margin({0,3,0,0});
            append(lines,meta);
        }
        append(g,lines);
        b.Content(g);
        Automation::AutomationProperties::SetName(b,title);
        add(b);
    }
    #include "reader.h"
    #include "accounts.h"
    #include "actions.h"
    #include "collaboration.h"
    #include "workflows.h"
    #include "alerts.h"
    #include "inbox.h"
    #include "discussions.h"
    #include "editor.h"
    #include "pulls.h"
    #include "issues.h"
    #include "batch.h"
    #include "projects.h"
    #include "repository.h"
    #include "delivery.h"
    #include "pages.h"
};
int __stdcall wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    init_apartment();
    Application::Start([](auto&&){make<App>();});
    return 0;
}



