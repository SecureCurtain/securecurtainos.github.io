import React from 'react';

export type TuxTool = 'swatter' | 'net' | 'none' | 'both';
export type TuxAction = 'running' | 'idle' | 'walk' | 'run' | 'swing' | 'catch' | 'swatting' | 'netting' | 'skidding' | 'tripping' | 'celebrating';

export interface TuxCartoonSpriteProps {
  tool?: TuxTool;
  action?: TuxAction;
  facingRight?: boolean;
  runCycle?: number;
  actionProgress?: number;
  targetAngle?: number;
  scale?: number;
}

export const TuxCartoonSprite: React.FC<TuxCartoonSpriteProps> = ({
  tool = 'swatter',
  action = 'running',
  facingRight = true,
  runCycle = 0,
  actionProgress = 0,
  scale = 1.0,
}) => {
  const legOffset = Math.sin(runCycle || 0) * 8;
  const isNet = tool === 'net';

  return (
    <div
      className="relative select-none"
      style={{
        width: 80 * scale,
        height: 96 * scale,
        transform: `scaleX(${facingRight ? 1 : -1})`,
        transformOrigin: 'bottom center',
      }}
    >
      <svg
        viewBox="0 0 100 120"
        className="w-full h-full drop-shadow-md overflow-visible"
      >
        {/* Tux Feet */}
        <ellipse cx={40 + legOffset} cy="108" rx="14" ry="6" fill="#f59e0b" />
        <ellipse cx={60 - legOffset} cy="108" rx="14" ry="6" fill="#d97706" />

        {/* Tux Main Body */}
        <ellipse cx="50" cy="65" rx="34" ry="42" fill="#111827" />

        {/* White Belly */}
        <ellipse cx="50" cy="70" rx="22" ry="30" fill="#f8fafc" />

        {/* Tux Wings / Flippers */}
        <path
          d={action === 'swatting' ? "M 20 50 Q 5 35 15 20" : "M 22 55 Q 8 65 14 85"}
          stroke="#111827"
          strokeWidth="12"
          strokeLinecap="round"
          fill="none"
        />

        {/* Tux Eyes */}
        <ellipse cx="44" cy="40" rx="6" ry="8" fill="#ffffff" />
        <ellipse cx="56" cy="40" rx="6" ry="8" fill="#ffffff" />
        <circle cx={facingRight ? 46 : 42} cy="40" r="3" fill="#000000" />
        <circle cx={facingRight ? 58 : 54} cy="40" r="3" fill="#000000" />

        {/* Tux Beak */}
        <polygon points="44,48 56,48 50,60" fill="#f59e0b" />

        {/* Handheld Tool: Fly Swatter or Net */}
        {tool !== 'none' && (
          <g transform={`translate(${facingRight ? 65 : 15}, 35) rotate(${action === 'swatting' || action === 'netting' ? Math.sin(actionProgress * Math.PI) * 45 : -15})`}>
            {/* Handle Pole */}
            <rect x="-2" y="0" width="4" height="55" fill="#854d0e" rx="2" />

            {isNet ? (
              /* Butterfly Net */
              <g transform="translate(0, -10)">
                <ellipse cx="0" cy="0" rx="18" ry="14" fill="none" stroke="#60a5fa" strokeWidth="3" />
                <path d="M -18 0 Q 0 35 18 0 Z" fill="rgba(147, 197, 253, 0.45)" stroke="#93c5fd" strokeDasharray="3,3" />
              </g>
            ) : (
              /* Fly Swatter Head */
              <g transform="translate(-14, -28)">
                <rect x="0" y="0" width="28" height="28" fill="#ef4444" rx="4" opacity="0.9" />
                <line x1="7" y1="0" x2="7" y2="28" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
                <line x1="14" y1="0" x2="14" y2="28" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
                <line x1="21" y1="0" x2="21" y2="28" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
                <line x1="0" y1="7" x2="28" y2="7" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
                <line x1="0" y1="14" x2="28" y2="14" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
                <line x1="0" y1="21" x2="28" y2="21" stroke="#ffffff" strokeWidth="1" opacity="0.6" />
              </g>
            )}
          </g>
        )}
      </svg>
    </div>
  );
};
