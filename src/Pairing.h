#pragma once
#include "Companion.h"
#include "qr/qrcodegen.hpp"

namespace astra {
// The link lives only for this sharing session. Render the QR locally with a
// four-module white border and integer cell sizes, including at small sizes.
inline juce::Image pairingImage(const S& link) {
    auto qr=qrcodegen::QrCode::encodeText(link.toRawUTF8(),qrcodegen::QrCode::Ecc::MEDIUM);
    int side=qr.getSize();
    int cell=280/(side+8);
    juce::Image image(juce::Image::RGB,280,280,false);
    juce::Graphics g(image);
    g.fillAll(juce::Colours::white);
    g.setColour(juce::Colours::black);
    int pad=(280-side*cell)/2;
    for (int y=0;y<side;++y)
        for (int x=0;x<side;++x)
            if (qr.getModule(x,y)) g.fillRect(pad+x*cell,pad+y*cell,cell,cell);
    return image;
}

class Pairing final : public juce::Component {
public:
    Pairing() {
        addAndMakeVisible(network);
        addAndMakeVisible(share);
        addAndMakeVisible(copy);
        network.setComponentID("network");
        share.setComponentID("share");
        copy.setComponentID("copy");
        share.onClick=[this]{
            if (active()) { stop(); return; }
            error=server.start(network.getText().upToFirstOccurrenceOf(" ",false,false));
            if (active()) code=pairingImage(server.url());
            update();
        };
        copy.onClick=[this]{
            if (!active()) return;
            juce::SystemClipboard::copyTextToClipboard(server.url());
            copied=Clock::now();
            update();
        };
        network.onChange=[this]{ error.clear(); repaint(); };
        update();
    }

    void chooseNetwork() {
        if (active()) return;
        auto last=network.getText();
        auto ips=Companion::addresses();
        network.clear(juce::dontSendNotification);
        network.addItemList(ips,1);
        network.setSelectedItemIndex(std::max(0,ips.indexOf(last)),juce::dontSendNotification);
        error.clear();
    }

    bool active() const { return server.active(); }
    void stop() {
        server.stop();
        code={};
        error.clear();
        copied={};
        update();
    }
    void publish(const View& v) {
        if (!active()) return;
        server.publish(v);
        if (server.viewers()!=viewers || (copied!=Time{} && seconds(copied,Clock::now())>2)) {
            copied={};
            update();
        }
    }
    void resized() override {
        network.setBounds(365,158,240,36);
        share.setBounds(618,158,163,36);
        copy.setBounds(365,215,130,34);
    }
    void paint(juce::Graphics& g) override {
        const juce::Colour mint{0xff8de1c5},muted{0xffbdc9ce};
        g.setColour(juce::Colour(0xff161b21));
        g.fillRoundedRectangle(24,24,308,360,14);
        if (active()) {
            g.drawImageAt(code,38,38);
        } else {
            g.setColour(mint);
            g.drawRoundedRectangle(110,76,136,194,16,3);
            g.fillRoundedRectangle(161,252,34,3,1);
            int heights[]={20,45,72,32,54,23};
            for (int i=0;i<6;++i)
                g.fillRoundedRectangle(143.f+13*i,164.f-heights[i]*0.5f,6.f,float(heights[i]),3);
        }
        g.setColour(mint);
        g.setFont(juce::FontOptions(16.f,juce::Font::bold));
        g.drawText(active()?S(viewers)+(viewers==1?" screen connected":" screens connected"):"Sharing is off",
                   28,329,300,36,juce::Justification::centred);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(25.f,juce::Font::bold));
        g.drawText("Phone & tablet",365,23,416,37,juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(16.f));
        g.setColour(muted);
        const bool local=network.getText()=="127.0.0.1";
        S tip=local ? "This address works only on this PC. For a phone, choose the PC's Wi-Fi or Ethernet address." :
            active() ? "On the same network, scan the code with your phone or tablet camera. Keep this plug-in window open." :
            "Connect both devices to the same trusted network. Choose this PC's address and start sharing.";
        g.drawFittedText(tip,365,62,418,62,juce::Justification::centredLeft,3);
        g.drawText("Network address",365,126,400,26,juce::Justification::centredLeft);
        if (active()) g.drawText(server.url().upToFirstOccurrenceOf("/#",false,false),506,215,276,34,juce::Justification::centredLeft);
        else g.drawText(error.isEmpty()?"No app or account needed.":error,365,215,416,34,juce::Justification::centredLeft);
        g.setColour(mint);
        g.drawText("Read-only  /  Local HTTP",365,266,416,28,juce::Justification::centredLeft);
        g.setColour(muted);
        g.drawFittedText("Shares recent feedback, timing and listening status. Anyone with the link on this network can read it. Traffic is unencrypted. Stop sharing to revoke the link.",
                         365,295,415,88,juce::Justification::centredLeft,4);
    }
private:
    Companion server;
    juce::ComboBox network;
    juce::TextButton share{"Start sharing"},copy{"Copy link"};
    juce::Image code;
    S error;
    Time copied{};
    int viewers=0;
    void update() {
        viewers=server.viewers();
        network.setEnabled(!active());
        copy.setVisible(active());
        copy.setButtonText(copied==Time{}?"Copy link":"Copied");
        share.setButtonText(active()?"Stop sharing":"Start sharing");
        repaint();
    }
};
}
