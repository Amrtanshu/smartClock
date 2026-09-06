from kivy.app import App
from kivy.core.window import Window
from kivy.uix.screenmanager import ScreenManager, Screen
from kivy.uix.boxlayout import BoxLayout
from kivy.uix.label import Label
from kivy.core.text import LabelBase

Window.size = (800, 480)
Window.borderless = False
Window.fullscreen = False
Window.show_cursor = False

LabelBase.register(
    name='Roboto',
    fn_regular='Resources/Roboto-Thin.ttf',
    fn_bold='Resources/Roboto-Medium.ttf'
)


class TestScreen(Screen):
    pass


class TestApp(App):
    def build(self):
        sm = ScreenManager()
        sm.add_widget(TestScreen(name='test'))
        return sm


TestApp().run()