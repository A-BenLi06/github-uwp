#pragma once
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.UI.Xaml.Markup.h>

// Only instantiate RS3 types and resolve RS3 resources after the contract check.
namespace fluent {
using Windows::Foundation::Metadata::ApiInformation;
inline bool supported(){
#ifdef BRANCH_TEST_RS2
    return false;
#else
    static bool const available=ApiInformation::IsApiContractPresent(
        L"Windows.Foundation.UniversalApiContract",5);
    return available;
#endif
}
inline Style reveal(){
    static Style const style=[]{
        try {
            return Markup::XamlReader::Load(LR"(<Button xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                Style="{StaticResource ButtonRevealStyle}"/>)").as<Button>().Style();
        }catch(hresult_error const&){return Style{nullptr};}
    }();
    return style;
}
inline Grid toolbar(){
    if(supported()){
        try {
            return Markup::XamlReader::Load(LR"(<Grid xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                Background="{ThemeResource SystemControlChromeMediumLowAcrylicWindowMediumBrush}"/>)").as<Grid>();
        }catch(hresult_error const&){}
    }
    return Grid{};
}
inline NavigationView navigation(){
    NavigationView pane{nullptr};
    try {
        pane=Markup::XamlReader::Load(LR"(
            <NavigationView xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml">
                <NavigationView.Resources>
                    <StaticResource x:Key="NavigationViewExpandedPaneBackground"
                        ResourceKey="SystemControlChromeMediumLowAcrylicWindowMediumBrush"/>
                </NavigationView.Resources>
            </NavigationView>)").as<NavigationView>();
    }catch(hresult_error const&){pane=NavigationView();}
    pane.IsSettingsVisible(false);
    pane.IsPaneToggleButtonVisible(false);
    pane.AlwaysShowHeader(false);
    pane.CompactPaneLength(48);
    pane.OpenPaneLength(224);
    pane.CompactModeThresholdWidth(600);
    pane.ExpandedModeThresholdWidth(820);
    if(ApiInformation::IsPropertyPresent(L"Windows.UI.Xaml.Controls.NavigationView",L"IsBackButtonVisible"))
        pane.IsBackButtonVisible(NavigationViewBackButtonVisible::Collapsed);
    return pane;
}
}
